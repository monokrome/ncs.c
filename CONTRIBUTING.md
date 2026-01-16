# Contributing to ncs.c

Thank you for your interest in contributing to the NCS file format reverse engineering project!

## Project Goal

Empirically reverse engineer the Borderlands 4 NCS (Nexus Config Store) binary format through hands-on parsing in C. We value **honest assessment** over optimistic claims.

## Current Understanding

**Real Understanding: 47.5%** (as of 2026-01-15)

See `README.md` and `docs/BINARY_SECTION_FINDINGS.md` for details on what we know vs don't know.

## How to Contribute

### Reporting Findings

If you discover something about the NCS format:

1. **Document what you found** with evidence (hex dumps, patterns, comparisons)
2. **Be honest about confidence level** - use the audit system's confidence scale:
   - HIGH: Fully understood
   - MEDIUM: Good understanding
   - LOW: Basic extraction, grammar unknown
   - VERY_LOW: Barely understood
3. **Update `docs/BINARY_SECTION_FINDINGS.md`** with your findings
4. **Run the audit** (`./ncs --audit report.log file.bin`) to verify impact

### Code Contributions

1. **Fork the repository**
2. **Create a feature branch** (`git checkout -b feat/your-feature`)
3. **Write clean, documented code**
   - Comment complex logic
   - Use descriptive variable names
   - Follow existing code style
4. **Test your changes** with test files in `/home/polar/Documents/Borderlands 4/ncsdata/`
5. **Run the audit** to ensure honest confidence levels
6. **Commit with clear messages** following conventional commits:
   - `feat:` for new features
   - `fix:` for bug fixes
   - `docs:` for documentation
   - `refactor:` for code cleanup

### Reverse Engineering Guidelines

#### DO:
- ✓ Work empirically from binary data
- ✓ Compare findings across multiple test files
- ✓ Document patterns you observe
- ✓ Use the audit system to track understanding
- ✓ Study existing parsers (bl4 Rust project) for insights
- ✓ Be skeptical of assumptions

#### DON'T:
- ✗ Claim understanding you don't have
- ✗ Generalize from single observations
- ✗ Assume bytes are what they look like (remember: TAG markers were wrong!)
- ✗ Trust decompiled exe - Borderlands4.exe is 700MB with Denuvo
- ✗ Over-generalize Crankster's JSON - it's his representation, not the binary structure

### What Needs Work

Priority areas (see `docs/BINARY_SECTION_FINDINGS.md` for details):

1. **Structured section grammar** (52.4% of file, VERY_LOW confidence)
   - How are 0x28-separated entries encoded?
   - What do the byte patterns mean?

2. **Bit-packed section grammar** (0.1% of file, LOW confidence)
   - Map 107 indices to field structure
   - Understand nested object encoding
   - Figure out array representation

3. **Format code meaning** (MEDIUM confidence)
   - Is "abcehijl" a field type schema?
   - Blueprint property markers?
   - Parser capability flags?

### Testing

Before submitting:

```bash
# Build
make clean && make

# Test with inv0
./ncs --audit /tmp/test.log "/home/polar/Documents/Borderlands 4/ncsdata/pakchunk0-Windows_0_P/Nexus-Data-inv0.bin"

# Verify confidence levels match your claims
cat /tmp/test.log
```

### Documentation Standards

- **Be specific**: "Found pattern X at offset Y" not "binary section uses tags"
- **Show evidence**: Include hex dumps, byte patterns, test file names
- **State confidence**: Use audit confidence levels (HIGH/MEDIUM/LOW/VERY_LOW)
- **Compare across files**: Verify patterns in multiple test files
- **Update audit**: Ensure code changes update confidence tracking

## Questions?

- Check `docs/BINARY_SECTION_FINDINGS.md` for current research
- Review `README.md` for project status
- Study test files in `/home/polar/Documents/Borderlands 4/ncsdata/`
- Look at bl4 Rust project (`../bl4/src/bl4-ncs/`) for reference implementations

## License

By contributing, you agree to license your contributions under the BSD 2-Clause License (see LICENSE file).
