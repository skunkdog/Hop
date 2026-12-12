#!/usr/bin/env bash
set -u
set -o pipefail

# MUST match exact IDs from: opencode models
MODELS=(
    "opencode/deepseek-v4.1-flash-free"
    "opencode/flint-v1.1-free"
    "opencode/hy4-flash-free"
    "opencode/iceman-free"
    "opencode/mimo-v2.6-flash-free"
    "opencode/muse-ember-1.1-free"
    "opencode/nemotron-3.5-lightning-free"
    "opencode/nemotron-3.5-super-vl-free"
    "opencode/subq-savant-1.4-free"
    "opencode/tidepool-alpha-free"
)

MODEL_IDX=0
MAX_ITERATIONS=50
SLEEP_BETWEEN=10

PROMPT="Read AGENTS.md and CHANGELOG_AI.md. Inspect the current codebase, come up with ONE impactful, self-contained improvement to make 'hop' a better 3D platformer, implement it cleanly in C11, verify with 'make clean && make && ./build/hop --headless --frames 120', and log a 1-line summary in CHANGELOG_AI.md."

XVFB=""
if command -v xvfb-run >/dev/null 2>&1; then
  XVFB="xvfb-run -a"
fi

rollback_changes() {
  git checkout -- .
}

verify_build() {
  local log="$1"
  {
    echo "--- [Verify 1/3] Standard build ---"
    timeout 60s make clean && timeout 60s make || return 1

    echo "--- [Verify 2/3] Headless smoke run (120 frames) ---"
    timeout 30s $XVFB ./build/hop --headless --frames 120 || return 1

    if grep -qE '^asan:' Makefile; then
      echo "--- [Verify 3/3] ASan build + headless check ---"
      timeout 60s make clean && timeout 60s make asan || return 1
      timeout 30s $XVFB ./build/hop --headless --frames 120 || return 1
      timeout 60s make clean && timeout 60s make || return 1
    fi
  } 2>&1 | tee -a "$log"
}

mkdir -p logs
touch CHANGELOG_AI.md

for ((i=1; i<=MAX_ITERATIONS; i++)); do
  CURRENT_MODEL="${MODELS[$MODEL_IDX]}"
  LOG_FILE="logs/iter_${i}_$(date +%H%M%S).log"
  echo "=========================================="
  echo "[$(date)] Iteration $i | Model: $CURRENT_MODEL"
  echo "=========================================="

  # Stream OpenCode output to stdout AND save to $LOG_FILE; pipefail preserves exit code
  timeout 600s opencode run --model "$CURRENT_MODEL" "$PROMPT" 2>&1 | tee "$LOG_FILE"
  EXIT_CODE=${PIPESTATUS[0]}

  if [ $EXIT_CODE -eq 124 ] || [ $EXIT_CODE -ne 0 ] || grep -Eqi "rate limit|limit reached|quota|too many requests|429|capacity|exhausted|timeout" "$LOG_FILE"; then
    echo "[$(date)] $CURRENT_MODEL hit limit, timeout, or error (exit $EXIT_CODE). Switching model..."
    MODEL_IDX=$(( (MODEL_IDX + 1) % ${#MODELS[@]} ))
    rollback_changes
    sleep 5
    continue
  fi

  if verify_build "$LOG_FILE"; then
    if [ -n "$(git status --porcelain)" ]; then
      SUMMARY=$(tail -n 1 CHANGELOG_AI.md | tr -d '\r')
      git add -A
      git commit -m "auto(iter $i): ${SUMMARY:-autonomous improvement} [$CURRENT_MODEL]"
      echo "[$(date)] Committed iteration $i: $SUMMARY"
    else
      echo "[$(date)] No changes made on iteration $i. Rotating model..."
      MODEL_IDX=$(( (MODEL_IDX + 1) % ${#MODELS[@]} ))
    fi
  else
    echo "[$(date)] Verification FAILED or timed out on iteration $i. Reverting..."
    rollback_changes
  fi

  sleep $SLEEP_BETWEEN
done
