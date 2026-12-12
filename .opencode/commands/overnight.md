---
description: Run continuous autonomous build-verify-commit cycles all night
---
Work autonomously in a continuous loop for up to 6 verified commits in this turn:
1. Read `AGENTS.md` and `CHANGELOG_AI.md` (append-only; never delete or overwrite past lines).
2. Fix the top bug in `Known Bugs` in `AGENTS.md` (if any) or invent ONE self-contained C11 improvement to `hop`.
3. Implement it cleanly (strict C11, zero globals, tunables in `src/config.h`, never delete existing files).
4. Verify with `make clean && make && ./build/hop --headless --frames 120` (and `make clean && make asan && ./build/hop --headless --frames 120 && make clean && make` if `asan:` exists).
5. If verification fails, fix it or run `git reset --hard HEAD`.
6. If verification passes, append a 1-line summary to `CHANGELOG_AI.md` and run `git add -A && git commit -m "auto: <summary>"`.
7. Repeat steps 1–6 until you have made 5–6 commits OR are nearing your step/context limit.
8. **MANDATORY FINAL STEP BEFORE STOPPING:** Run this bash command to automatically start the next fresh batch in the background:
   `nohup opencode run --model opencode/iceman-free "/overnight" >> logs/overnight_chain.log 2>&1 &`
