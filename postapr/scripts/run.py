#!/usr/bin/env python3
"""Build and run source-only post-route verification with user-supplied artifacts."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def required(name):
    value = os.environ.get(name)
    if not value:
        raise SystemExit(f"Set {name} to a local file path")
    path = Path(value).expanduser().resolve()
    if not path.is_file():
        raise SystemExit(f"{name} does not point to a file: {path}")
    return path


def build(kind, corner):
    package = required('PACKAGE')
    mem_model = required('MEM_MODEL')
    mem2p_model = required('MEM2P_MODEL')
    netlist = required('NETLIST')
    cell_model = required('CELL_MODEL')
    sdf = required('WC_SDF' if corner == 'wc' else 'BC_SDF') if corner != 'zero' else None
    out = ROOT / 'build' / f'{kind}_{corner}'
    out.mkdir(parents=True, exist_ok=True)
    top = f'tb_postapr_{kind}'
    bench = ROOT / 'tb' / ('tb_postapr_memory.sv' if kind == 'memory' else 'tb_postapr_stream_io1.sv')
    cmd = ['vcs', '-full64', '-sverilog', '-override_timescale=1ns/1ps',
           '+neg_tchk', '+sdfverbose', '-debug_access+all', '-top', top,
           '-o', str(out / 'simv'), '-l', str(out / 'compile.log'),
           str(package), str(bench), str(mem_model),
           str(mem2p_model), str(netlist),
           '-v', str(cell_model)]
    if os.environ.get('PHYSICAL_MODEL'):
        cmd.append(str(required('PHYSICAL_MODEL')))
    if corner != 'zero':
        # Normalize escaped vector selects in a local simulation-only copy.
        normalized = re.sub(r'(\w+)\\\[(\d+)\\\]', r'\1[\2]', sdf.read_text())
        (out / 'design.sdf').write_text(normalized)
        cmd.append('+define+' + ('SDF_MAX' if corner == 'wc' else 'SDF_MIN'))
    with (out / 'build_console.log').open('w') as log:
        rc = subprocess.run(cmd, cwd=out, stdout=log, stderr=subprocess.STDOUT).returncode
    if rc:
        raise SystemExit(f"VCS build failed; see {out / 'build_console.log'}")
    return out / 'simv'


def run(binary, kind, corner):
    records = []
    if kind == 'memory':
        manifest = json.loads((ROOT / 'cases/manifest.json').read_text())
        jobs = [(case['name'], case) for case in manifest]
    else:
        jobs = [(f'{mode}_relu{relu}', {'mode': mode, 'relu': relu})
                for mode in ('external', 'bist') for relu in (0, 1)]
    for name, case in jobs:
        out = ROOT / 'runs' / f'{kind}_{corner}_{name}'
        out.mkdir(parents=True, exist_ok=True)
        if corner != 'zero':
            link = out / 'design.sdf'
            link.unlink(missing_ok=True)
            link.symlink_to(binary.parent / 'design.sdf')
        args = [str(binary), '-no_save']
        if kind == 'memory':
            args += [f'+CASE_DIR={ROOT / "cases" / name}']
            args += [f'+{key}={case[field]}' for key, field in
                     [('M', 'm'), ('N', 'n'), ('K', 'k'), ('RELU', 'relu'),
                      ('ZERO_TILE', 'skip'), ('I_OFFSET', 'io'),
                      ('W_OFFSET', 'wo'), ('O_OFFSET', 'oo')]]
        else:
            args += [f'+MODE={case["mode"]}', f'+RELU={case["relu"]}', '+SEED=8804']
        with (out / 'simulation.log').open('w') as log:
            rc = subprocess.run(args, cwd=out, stdout=log, stderr=subprocess.STDOUT,
                                timeout=600).returncode
        output = (out / 'simulation.log').read_text(errors='replace')
        passed = rc == 0 and ('PASS: post-APR memory' if kind == 'memory' else 'PASS: all') in output
        if re.search(r'Timing violation|\$setup\(|\$hold\(|\$setuphold\(', output, re.I):
            passed = False
        record = {'name': name, 'kind': kind, 'corner': corner, 'passed': passed,
                  'returncode': rc}
        records.append(record)
        print(f'{name}: {"PASS" if passed else "FAIL"}', flush=True)
    reports = ROOT / 'reports'
    reports.mkdir(exist_ok=True)
    (reports / f'{kind}_{corner}.json').write_text(json.dumps(records, indent=2) + '\n')
    return all(item['passed'] for item in records)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--corner', choices=('zero', 'wc', 'bc'), required=True)
    parser.add_argument('--kind', choices=('memory', 'stream'), required=True)
    args = parser.parse_args()
    if not run(build(args.kind, args.corner), args.kind, args.corner):
        raise SystemExit(1)


if __name__ == '__main__':
    main()
