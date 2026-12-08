#!/usr/bin/env python3
"""Run the C++ model and export memory images for the fixed 4x4 Park RTL."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


def read_matrix(path, rows, cols):
    lines = path.read_text().splitlines()
    if len(lines) != rows:
        raise ValueError(f"{path}: expected {rows} rows")
    matrix = []
    for line in lines:
        tokens = line.split()
        if len(tokens) != cols or any(len(t) != 2 or any(c not in '0123456789abcdefABCDEF' for c in t) for t in tokens):
            raise ValueError(f"{path}: expected {cols} two-digit hex bytes per row")
        matrix.append([signed(int(t, 16)) for t in tokens])
    return matrix


def signed(byte):
    return byte - 256 if byte >= 128 else byte


def read_memory(path, rows, cols, offset):
    # Deliberately accept a strict, reproducible subset of readmemh syntax:
    # one 32-bit word per line, beginning at address zero.
    tokens = path.read_text().split()
    if not offset + rows * (cols // 4) <= len(tokens) <= 1024:
        raise ValueError(f"{path}: insufficient words or memory exceeds 1024 words")
    if any(len(t) != 8 or any(c not in '0123456789abcdefABCDEF' for c in t) for t in tokens):
        raise ValueError(f"{path}: expected 8 hex digits per word, no @addresses/comments")
    words = [int(t, 16) for t in tokens]
    return [[signed((words[offset + (c // 4) * rows + r] >> (8 * (c % 4))) & 255)
             for c in range(cols)] for r in range(rows)]


def write_matrix(path, matrix):
    path.write_text(''.join(' '.join(f'{v & 255:02X}' for v in row) + '\n' for row in matrix))


def memory_image(matrix, offset, bits):
    rows, cols = len(matrix), len(matrix[0])
    words = [0] * 1024
    for r in range(rows):
        for c in range(cols):
            words[offset + (c // 4) * rows + r] |= (matrix[r][c] & ((1 << bits) - 1)) << (bits * (c % 4))
    return ''.join(f'{word:0{bits}X}\n' for word in words)


def build_binary(binary):
    sources = sorted((Path(__file__).resolve().parent / 'src').glob('*.cpp'))
    if not sources:
        raise ValueError('C++ sources not found next to rtl_golden.py')
    binary.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) +
                   ['-std=c++11', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic'] +
                   [str(p) for p in sources] + ['-o', str(binary)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ('m', 'n', 'k'):
        parser.add_argument('--' + flag, type=int, required=True)
    parser.add_argument('--a', type=Path, required=True)
    parser.add_argument('--b', type=Path, required=True)
    parser.add_argument('--input-format', choices=('matrix', 'hex'), default='matrix')
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--relu', action='store_true')
    for flag in ('i-offset', 'w-offset', 'o-offset'):
        parser.add_argument('--' + flag, type=int, default=0)
    parser.add_argument('--binary', type=Path, help='Use an already compiled C++ simulator; otherwise build temporarily')
    args = parser.parse_args()
    try:
        if any(x < 4 or x > 64 or x % 4 for x in (args.m, args.n, args.k)):
            raise ValueError('M, N, K must be multiples of four from 4 through 64')
        for offset, count in ((args.i_offset, args.m * args.k // 4),
                              (args.w_offset, args.k * args.n // 4),
                              (args.o_offset, args.m * args.n // 4)):
            if offset < 0 or offset + count > 1024:
                raise ValueError('offset plus matrix word count must fit a 1024-word memory')
        # Prevent exports from overwriting the source inputs.
        outputs = ('A.txt', 'B.txt', 'C_golden.txt', 'ACT_MEM.hex', 'WEIGHT_MEM.hex', 'OUTPUT_MEM.hex', 'case.json')
        if any((args.output_dir / name).resolve() in (args.a.resolve(), args.b.resolve()) for name in outputs):
            raise ValueError('Use an output directory separate from source input files')
        if args.input_format == 'matrix':
            a = read_matrix(args.a, args.m, args.k)
            b = read_matrix(args.b, args.k, args.n)
        else:
            a = read_memory(args.a, args.m, args.k, args.i_offset)
            b = read_memory(args.b, args.k, args.n, args.w_offset)
        with tempfile.TemporaryDirectory(prefix='systolic-golden-') as tmp:
            tmp = Path(tmp)
            binary = args.binary.resolve() if args.binary else tmp / 'simulator'
            if not args.binary:
                build_binary(binary)
            write_matrix(tmp / 'A.txt', a)
            write_matrix(tmp / 'B.txt', b)
            subprocess.run([str(binary), '4', '4', str(args.m), str(args.n), str(args.k),
                            str(tmp / 'A.txt'), str(tmp / 'B.txt'), str(tmp / 'C.txt')], check=True)
            c = read_matrix(tmp / 'C.txt', args.m, args.n)
        if args.relu:
            c = [[max(0, value) for value in row] for row in c]
        args.output_dir.mkdir(parents=True, exist_ok=True)
        write_matrix(args.output_dir / 'A.txt', a)
        write_matrix(args.output_dir / 'B.txt', b)
        write_matrix(args.output_dir / 'C_golden.txt', c)
        for name, matrix, offset, bits in [('ACT_MEM.hex', a, args.i_offset, 8),
                                         ('WEIGHT_MEM.hex', b, args.w_offset, 8),
                                         ('OUTPUT_MEM.hex', c, args.o_offset, 16)]:
            (args.output_dir / name).write_text(memory_image(matrix, offset, bits))
        config = dict(i_rows=args.m, w_rows=args.k, w_cols=args.n,
                      i_offset=args.i_offset, w_offset=args.w_offset, psum_offset=args.o_offset,
                      relu=int(args.relu), input_words=args.m * args.k // 4,
                      weight_words=args.k * args.n // 4, output_words=args.m * args.n // 4,
                      memory_depth=1024, golden_source='C++ multiply_tiled; optional final ReLU in adapter')
        (args.output_dir / 'case.json').write_text(json.dumps(config, indent=2) + '\n')
        print(f'Generated C++ golden and RTL memory images: {args.output_dir}')
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'Error: {error}\n')


if __name__ == '__main__':
    main()
