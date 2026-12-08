# Portable post-route verification sources

This source-only copy contains self-checking memory and external/BIST benches, a golden arithmetic model, and reproducible test cases. It excludes the routed netlist, timing data, cell libraries, generated waveforms, build products, logs, and process-specific reports. These artifacts must be supplied locally and must not be committed here.

The memory bench compares every expected output word and checks write bounds. The streaming bench checks external outputs, valid timing, and BIST signatures against independent models. Fixed seed 8804 makes randomized scenarios reproducible. Timing-aware runs require an SDF file and a compatible cell simulation model; zero-delay runs do not use SDF. Passing functional simulation alone is not timing sign-off.

Required environment variables for `postapr/scripts/run.py`: `NETLIST`, `PACKAGE`, `MEM_MODEL`, `MEM2P_MODEL`, and `CELL_MODEL`. If the netlist includes physical-only cells absent from the cell model, also set `PHYSICAL_MODEL` to a local simulation model for them. For `--corner wc` or `bc`, also set `WC_SDF` or `BC_SDF`. All values are paths to files supplied outside this copy. A VCS installation must be on `PATH`.

Examples:

```bash
python3 postapr/scripts/run.py --corner zero --kind memory
python3 postapr/scripts/run.py --corner wc --kind stream
```

Generated content goes under `postapr/build`, `postapr/runs`, and `postapr/reports`; `.gitignore` excludes it. Do not add external technology files to the repository.
