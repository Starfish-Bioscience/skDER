# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.4.1] - 2026-01-23

### Added
- New `parks2020_reduced` scoring mode based on Parks et al. 2020 / CoverM galah
  - Formula: `Completeness - 5×Contamination - 5×(num_contigs/100) - 5×(num_ambiguous_bases/100000)`
  - Penalizes fragmented assemblies and ambiguous bases
  - `num_contigs` and `num_ambiguous_bases` are automatically computed from FASTA files

### Removed
- `--strain-het-weight` parameter (strain_heterogeneity not available in CheckM2)
- `--size-weight` parameter (always 0, unused)
- `strain_heterogeneity` column support in genome-info files (not computed by CheckM2)

### Changed
- Simplified genome-info format (only genome, completeness, contamination required)
- Simplified drep formula: `Completeness×comW - Contamination×conW + log₁₀(N50)×n50W`
- Updated documentation for all scoring modes

## [1.4.0] - 2026-01-21

### Added
- New `--scoring-mode` option with three scoring modes for representative genome selection:
  - `original` (default): N50 × Connectivity (unchanged from previous versions)
  - `drep`: dRep-like formula with genome quality metrics (completeness, contamination)
  - `hybrid`: Combines skDER's connectivity approach with genome quality metrics
- New `--genome-info` option to provide genome quality metrics from CheckM/CheckM2
  - **REQUIRED** when using `--scoring-mode drep` or `--scoring-mode hybrid`
  - Accepts CSV or TSV format (auto-detected)
  - Columns accessed by name (order-independent, like pandas read_csv)
  - Required columns: genome, completeness, contamination
- Configurable scoring weights for fine-tuning drep/hybrid modes:
  - `--completeness-weight` (default: 1.0)
  - `--contamination-weight` (default: 5.0)
  - `--n50-weight` (default: 0.5)
- Apptainer container definition (`container/skder.def`)
- Container build script (`container/build-container.sh`)
- Test files for scoring mode validation (`test_case/test_genome_info*.tsv`)
- Documentation for scoring modes in README.md
- This CHANGELOG.md file

### Changed
- Updated `skDERcore.cpp` and `skDERsum.cpp` to support multiple scoring modes
- Updated `skder.py` to pass scoring parameters to C++ binaries
- Updated CLI in `bin/skder` with new scoring options

### Notes
- Default behavior unchanged (scoring-mode defaults to 'original')
- Full backward compatibility maintained with previous versions

### Differences from dRep scoring formula
The `drep` scoring mode implements a formula **inspired by** dRep but with some differences:

1. **No centrality term**: dRep includes `(centrality - S_ani) × centW` which rewards genomes
   central to their cluster. This is not implemented because skDER uses a different clustering
   approach and already captures cluster centrality through its "connectivity" metric.

2. **No genome size or strain_heterogeneity terms**: These have minimal practical impact since
   completeness and contamination dominate the scoring. Note: CheckM2 does not compute
   strain_heterogeneity (only CheckM v1 did).

## [1.3.4] - Previous release

- Patch to account for updates to dependency
