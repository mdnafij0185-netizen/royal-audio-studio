# AI handoff

Read in order: this file, PROJECT_STATUS.md, MASTER_PLAN.md, TASK_TRACKER.md, docs/USER_ANSWERS.md,
TECHNICAL_ARCHITECTURE.md, KNOWN_ISSUES.md, NEXT_STEPS.md, docs/MASTER_PROMPT.md.
Then check the real code and run the tests. Do not trust these notes blindly.

## Project
Royal Audio Studio: a free, open-source Windows audio workstation for voiceover, with reference
voice matching that keeps the user's own identity (never voice cloning).

## Rules
Simple Bangla. Plan each phase and get approval before coding. Never call a phase complete without
a successful test by the user. No paid services, no large models, no architecture change without approval.
Never delete user files without permission. Update these documents and make a ZIP backup after each phase,
and before running out of session limit.

## State
0.9.0 (gate, tone graph, installer, reverb, pause remover, user presets, de-esser, limiter, loudness, reference voice matching, themes, precise cutting, voice presets on top of voice editor + recorder + music tracks with ducking + MP3 export) written; Linux build and tests pass; Windows unverified.
The user uploads ZIP contents to the repository by hand (GitHub account not linked to Claude). The public repo can be cloned
read-only to see what was uploaded. The user once uploaded into a subfolder by mistake: check that files are in the repo ROOT.
The workflow file build.yml handles both layouts. Layout and dependencies: TECHNICAL_ARCHITECTURE.md.
