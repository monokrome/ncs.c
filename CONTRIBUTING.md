# Contributing to ncs.c

## Project Goal

Reverse engineer the Borderlands 4 NCS (Nexus Config Store) binary format through hands-on parsing in C.

## How to Contribute

### Code Contributions

1. Fork the repository
2. Create a feature branch (`git checkout -b feat/your-feature`)
3. Write tests for your changes
4. Run the test suite: `make clean && make && cc -Iinclude -Isrc tests/test_main.c src/*.c -o test_runner && ./test_runner`
5. Commit with conventional commits (`feat:`, `fix:`, `refactor:`, `test:`, `docs:`)
6. Open a pull request

### Reporting Findings

If you discover something about the NCS format:

1. Document what you found with evidence (hex dumps, patterns, comparisons)
2. Be honest about confidence level — use the audit system's scale (HIGH/MEDIUM/LOW/VERY_LOW)
3. Verify patterns across multiple files before generalizing
4. Update `docs/BINARY_SECTION_FINDINGS.md` with findings

### Reverse Engineering Guidelines

- Work empirically from binary data
- Compare findings across multiple test files
- Be skeptical of assumptions — bytes are not always what they look like
- Don't generalize from single observations

## License

By contributing, you agree to license your contributions under the BSD 2-Clause License (see LICENSE).
