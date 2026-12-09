#!/usr/bin/env bash
# End-to-end check of sd-server's GET /metrics against a running model.
#
# Starts sd-server with an API key and --max-queued-requests 1, sends three
# overlapping /sdapi/v1/txt2img requests and checks that:
#   - /metrics answers without the key (and a protected route does not);
#   - while they overlap, sdcpp_jobs_queued is 1 and sdcpp_jobs_running is 1;
#   - the third request gets 429 and the counters end at 2x200 + 1x429,
#     2 images and 2 histogram samples.
#
# Usage: scripts/bud/check_metrics.sh <sd-server> <model> [threads] [port]
# Needs curl and python3. A 1-step model (SD-Turbo) keeps it short.
set -euo pipefail

SERVER=${1:?sd-server binary}
MODEL=${2:?model file}
THREADS=${3:-8}
PORT=${4:-18089}
BASE="http://127.0.0.1:${PORT}"
WORK=$(mktemp -d)
KEY="metrics-check-$$"
PID=""
cleanup() {
    [ -n "$PID" ] && kill "$PID" 2>/dev/null && wait "$PID" 2>/dev/null || true
    rm -rf "$WORK"
}
trap cleanup EXIT

fail() { echo "FAIL: $*" >&2; exit 1; }
metric() { curl -sf "$BASE/metrics" | awk -v m="$1" '$1 == m { print $2 }'; }

"$SERVER" -m "$MODEL" -t "$THREADS" --listen-port "$PORT" --api-key "$KEY" \
    --max-queued-requests 1 --preload --model-dir "$WORK" >"$WORK/server.log" 2>&1 &
PID=$!

for _ in $(seq 1 600); do
    [ "$(curl -s -o /dev/null -w '%{http_code}' "$BASE/health")" = 200 ] && break
    kill -0 "$PID" 2>/dev/null || { cat "$WORK/server.log" >&2; fail "server exited"; }
    sleep 1
done
[ "$(curl -s -o /dev/null -w '%{http_code}' "$BASE/health")" = 200 ] || fail "model never became ready"

[ "$(curl -s -o /dev/null -w '%{http_code}' "$BASE/metrics")" = 200 ] || fail "/metrics needs a key"
[ "$(curl -s -o /dev/null -w '%{http_code}' -I "$BASE/metrics")" = 200 ] || fail "HEAD /metrics needs a key"
[ "$(curl -s -o /dev/null -w '%{http_code}' "$BASE/sdapi/v1/options")" = 401 ] || fail "protected route open without key"
[ "$(curl -s -o /dev/null -w '%{http_code}' -X POST "$BASE/metrics")" != 200 ] || fail "POST /metrics accepted"
[ "$(metric sdcpp_model_loaded)" = 1 ] || fail "sdcpp_model_loaded != 1"
[ "$(metric sdcpp_jobs_queued)" = 0 ] || fail "queued != 0 at rest"

CLIENTS=()
BODY='{"prompt":"a lighthouse on a cliff at sunset","width":512,"height":512,"steps":1,"cfg_scale":1,"seed":1}'
for i in 1 2 3; do
    curl -s -o "$WORK/r$i.json" -w '%{http_code}\n' -H "Authorization: Bearer $KEY" \
        -H 'Content-Type: application/json' -d "$BODY" "$BASE/sdapi/v1/txt2img" >"$WORK/code$i" &
    CLIENTS+=($!)
    sleep 0.3
done

sleep 0.5
QUEUED=$(metric sdcpp_jobs_queued)
RUNNING=$(metric sdcpp_jobs_running)
echo "while overlapping: sdcpp_jobs_queued=$QUEUED sdcpp_jobs_running=$RUNNING"
wait "${CLIENTS[@]}"
CODES=$(cat "$WORK"/code? | sort | tr '\n' ' ')
echo "status codes: $CODES"

curl -sf "$BASE/metrics" >"$WORK/metrics.txt"
grep '^sdcpp_' "$WORK/metrics.txt"

[ "$QUEUED" = 1 ] || fail "expected 1 queued while overlapping, got $QUEUED"
[ "$RUNNING" = 1 ] || fail "expected 1 running while overlapping, got $RUNNING"
[ "$CODES" = "200 200 429 " ] || fail "expected 200 200 429, got $CODES"
grep -qx 'sdcpp_requests_total{route="/sdapi/v1/txt2img",code="200"} 2' "$WORK/metrics.txt" || fail "200 count"
grep -qx 'sdcpp_requests_total{route="/sdapi/v1/txt2img",code="429"} 1' "$WORK/metrics.txt" || fail "429 count"
grep -qx 'sdcpp_images_total 2' "$WORK/metrics.txt" || fail "images_total"
grep -qx 'sdcpp_generation_seconds_count 2' "$WORK/metrics.txt" || fail "histogram count"
grep -qx 'sdcpp_jobs_queued 0' "$WORK/metrics.txt" || fail "queued != 0 after"
grep -qx 'sdcpp_jobs_running 0' "$WORK/metrics.txt" || fail "running != 0 after"
echo "PASS"
