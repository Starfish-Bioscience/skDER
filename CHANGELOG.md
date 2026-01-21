# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.4.0] - 2026-01-XX

### Added
- New `--scoring-mode` option with three scoring modes for representative genome selection:
  - `original` (default): N50 x Connectivity (unchanged from previous versions)
  - `drep`: dRep formula with genome quality metrics (completeness, contamination, strain heterogeneity)
  - `hybrid`: Combines skDER's connectivity approach with genome quality metrics
- New `--genome-info` option to provide genome quality metrics from CheckM/CheckM2
  - Accepts CSV or TSV format
  - Columns accessed by name (order-independent, like dRep)
  - Required columns: genome, completeness, contamination
  - Optional columns: strain_heterogeneity, length
- Configurable scoring weights for fine-tuning dRep/hybrid modes:
  - `--completeness-weight` (default: 1.0)
  - `--contamination-weight` (default: 5.0)
  - `--strain-het-weight` (default: 1.0)
  - `--n50-weight` (default: 0.5)
  - `--size-weight` (default: 0.0)
- Documentation for scoring modes in README.md
- This CHANGELOG.md file

### Changed
- Updated `skDERcore.cpp` and `skDERsum.cpp` to support multiple scoring modes
- Updated `skder.py` to pass scoring parameters to C++ binaries
- Updated CLI in `bin/skder` with new scoring options

### Notes
- Default behavior unchanged (scoring-mode defaults to 'original')
- Full backward compatibility maintained with previous versions
- Error handling: `--genome-info` is required when using drep or hybrid scoring modes

## [1.3.4] - Previous release

- Patch to account for updates to dependency
