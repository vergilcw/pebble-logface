# ADR 0004 — Original design; openly licensed fonts only

Status: **Proposed**

## Decision
- LogFace is an original face with its own name and visual identity. It may be *inspired by* other minimalist analog faces but copies no code, artwork, names or font files from them.
- Only fonts whose license allows embedding and redistribution (e.g. SIL Open Font License) are bundled. Each font's license file ships in `resources/fonts/`.
- Candidate fonts (to evaluate on-device): a squared, extended sans for the classic default look (e.g. **Michroma**, **Orbitron** or **Saira**, all OFL); **B612** (designed for cockpit-display legibility) and **Atkinson Hyperlegible** for aviator / high-legibility; a condensed sans (e.g. Barlow Condensed or Roboto Condensed) for large numerals on the rectangular display.

## Consequences
- Store-safe and shareable.
- The "classic" font option is chosen by look and feel among open fonts, not by copying a specific font.
