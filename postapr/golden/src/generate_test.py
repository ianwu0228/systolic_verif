#!/usr/bin/env python3
"""Generate deterministic matrix tests (default: 200 mixed-size cases)."""

from pathlib import Path
import random
import argparse
import tempfile


TESTDATA_DIR = Path(__file__).resolve().parent
TESTCASES_DIR = TESTDATA_DIR / "testcases"
CASE_LIST = TESTCASES_DIR / "cases.txt"
ARRAY_ROWS = 4
ARRAY_COLS = 4
TOTAL_CASES = 200


def saturate(value, bits):
    minimum = -(1 << (bits - 1))
    maximum = (1 << (bits - 1)) - 1
    return max(minimum, min(maximum, value))


def golden_matmul(a, b):
    """Independent bit-accurate oracle for the specified tiled operation."""
    m = len(a)
    k = len(b)
    n = len(b[0])
    result = [[0 for _ in range(n)] for _ in range(m)]

    for row in range(m):
        for col in range(n):
            psum = 0
            for k0 in range(0, k, ARRAY_ROWS):
                tile_sum = 0
                for offset in range(ARRAY_ROWS):
                    kk = k0 + offset
                    tile_sum += a[row][kk] * b[kk][col]
                psum = saturate(psum + tile_sum, 16)
            result[row][col] = saturate(psum, 8)

    return result


def random_matrix(rows, cols, rng, magnitude, sparse=False):
    minimum = -128 if magnitude == 128 else -magnitude
    maximum = min(127, magnitude)
    return [
        [
            0 if sparse and rng.random() < 0.70 else rng.randint(minimum, maximum)
            for _ in range(cols)
        ]
        for _ in range(rows)
    ]


def write_matrix(path, matrix):
    with path.open("w", encoding="ascii") as output_file:
        for row in matrix:
            output_file.write(" ".join(f"{value & 0xFF:02X}" for value in row))
            output_file.write("\n")


def write_packed_hex(path, matrix, bits):
    """One row per word, column zero in the least significant slot."""
    mask = (1 << bits) - 1
    with path.open("w", encoding="ascii") as output_file:
        for row in matrix:
            word = sum((value & mask) << (col * bits)
                       for col, value in enumerate(row))
            output_file.write(f"{word:0{len(row) * bits // 4}X}\n")


def write_case(name, a, b):
    case_dir = TESTCASES_DIR / name
    case_dir.mkdir(exist_ok=True)
    write_matrix(case_dir / "A.txt", a)
    write_matrix(case_dir / "B.txt", b)
    golden = golden_matmul(a, b)
    write_matrix(case_dir / "C_golden.txt", golden)
    # Milestone 1b: one 4-element row per memory word, no staggering.
    if len(a) == len(b) == 4 and all(len(row) == 4 for row in a + b):
        write_packed_hex(case_dir / "ACT_MEM.hex", a, 8)
        write_packed_hex(case_dir / "WEIGHT_MEM.hex", b, 8)
        write_packed_hex(case_dir / "OUTPUT_MEM.hex", golden, 16)
    print(f"generated {name}")


def build_generated_cases(count=TOTAL_CASES, size=None):
    cases = []
    dimensions = tuple(range(4, 65, 4))

    for index in range(1, count - 10 + 1):
        dimension_rng = random.Random(88040000 + index)
        if size is not None:
            m = n = k = size
        elif index == 1:
            m = n = k = 64
        else:
            m = dimension_rng.choice(dimensions)
            n = dimension_rng.choice(dimensions)
            k = dimension_rng.choice(dimensions)
        magnitude = (4, 8, 16, 32, 128)[index % 5]
        name = f"tc{index:03d}_random_{m}x{k}_{k}x{n}"
        cases.append((name, m, n, k, 880400 + index, magnitude))

    return cases


def directed_cases(size=64):
    """Square cases targeting range boundaries, cancellation and saturation."""
    def full(value):
        return [[value] * size for _ in range(size)]

    identity = [[int(i == j) for j in range(size)] for i in range(size)]
    mixed = [[(-128, -1, 0, 1, 127)[(i + j) % 5] for j in range(size)] for i in range(size)]
    rng = random.Random(88046464)
    yield "zero", full(0), full(-128)
    yield "identity", mixed, identity
    yield "positive_max", full(-128), full(-128)
    yield "negative_max", full(-128), full(127)
    yield "all_127", full(127), full(127)
    yield "positive_then_negative", full(-128), [[-128 if k < size // 2 else 127] * size for k in range(size)]
    yield "negative_then_positive", full(-128), [[127 if k < size // 2 else -128] * size for k in range(size)]
    yield "tile_sign_alternation", full(-128), [[-128 if (k // 4) % 2 == 0 else 127] * size for k in range(size)]
    yield "exact_cancellation", full(127), [[127 if k % 2 == 0 else -127] * size for k in range(size)]
    yield "full_range_random", random_matrix(size, size, rng, 128), random_matrix(size, size, rng, 128)


def write_case_list(cases):
    with CASE_LIST.open("w", encoding="ascii") as case_file:
        case_file.write("# name array_rows array_cols M N K\n")
        for name, m, n, k in cases:
            case_file.write(
                f"{name} {ARRAY_ROWS} {ARRAY_COLS} {m} {n} {k}\n"
            )


def main():
    global TESTCASES_DIR, CASE_LIST
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path,
                        help="Destination; defaults to a private directory under /tmp")
    parser.add_argument("--count", type=int, default=TOTAL_CASES,
                        help="Total cases including 10 directed cases (minimum 10)")
    parser.add_argument("--size", type=int,
                        help="Fixed square matrix size, a multiple of 4 from 4 to 64")
    args = parser.parse_args()
    if args.count < 10:
        parser.error("--count must be at least 10")
    if args.size is not None and (args.size < 4 or args.size > 64 or args.size % 4):
        parser.error("--size must be a multiple of 4 from 4 to 64")
    TESTCASES_DIR = args.output_dir or Path(tempfile.mkdtemp(prefix="systolic-cases-", dir="/tmp"))
    CASE_LIST = TESTCASES_DIR / "cases.txt"
    TESTCASES_DIR.mkdir(parents=True, exist_ok=True)
    generated_cases = build_generated_cases(args.count, args.size)

    for name, m, n, k, seed, magnitude in generated_cases:
        rng = random.Random(seed)
        sparse = int(name[2:5]) % 9 == 0 if name[2:5].isdigit() else False
        a = random_matrix(m, k, rng, magnitude, sparse)
        b = random_matrix(k, n, rng, magnitude, sparse)
        write_case(name, a, b)

    all_cases = [
        (name, m, n, k)
        for name, m, n, k, _, _ in generated_cases
    ]
    directed_size = args.size or 64
    for index, (label, a, b) in enumerate(directed_cases(directed_size), start=len(all_cases) + 1):
        name = f"tc{index:03d}_{label}_{directed_size}x{directed_size}_{directed_size}x{directed_size}"
        write_case(name, a, b)
        all_cases.append((name, directed_size, directed_size, directed_size))
    if len(all_cases) != args.count:
        raise RuntimeError(f"expected {args.count} cases, generated {len(all_cases)}")
    write_case_list(all_cases)
    print(f"wrote {CASE_LIST} ({len(all_cases)} cases)")


if __name__ == "__main__":
    main()
