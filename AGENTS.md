# Ultra Tropic — project notes

- Design spec: `UltraTropic_Design_Spec.md` (co-designed 2026-12-12) —
  read it before any build work. It records every owner decision.
- This module follows the main workspace rules in
  `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules/AGENTS.md`
  and the design guidance in that folder's `Designing for Rec Access.md`.
- RackAccess compatibility is first: standard widgets/params/ports only,
  clear specific names, contiguous groups in panel and tab order,
  tabbable status field, step-within-bar spoken convention
  ("Step 9, Bar 3").
- Slugs contain no spaces: plugin slug is `UltraTropic`.
- Build only on owner go-ahead; package plain-named test builds
  (`UltraTropic-mac-arm64.vcvplugin`) and clean-install with
  installed-vs-dist SHA-256 verification.
- Update `MemoryWrites.md` at every milestone.
