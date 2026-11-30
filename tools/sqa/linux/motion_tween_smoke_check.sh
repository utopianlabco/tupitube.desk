#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESK_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
DEFAULT_CLIENT_A="${DESK_ROOT}/clientA_log.txt"
DEFAULT_CLIENT_B="${DESK_ROOT}/clientB_log.txt"
DEFAULT_SERVER="$(cd "${DESK_ROOT}/../tupitube.server" && pwd)/server_log.txt"

CLIENT_A_LOG="${1:-${DEFAULT_CLIENT_A}}"
CLIENT_B_LOG="${2:-${DEFAULT_CLIENT_B}}"
SERVER_LOG="${3:-${DEFAULT_SERVER}}"

fail() {
  echo "FAIL: $1" >&2
  exit 1
}

require_file() {
  local file="$1"
  [[ -f "$file" ]] || fail "Missing log file: $file"
}

require_file "${CLIENT_A_LOG}"
require_file "${CLIENT_B_LOG}"
require_file "${SERVER_LOG}"

extract_native_motion_cmd() {
  local file="$1"
  awk '
    {
      line = $0
      gsub("\\\\\"", "\"", line)
    }
    line ~ /<command_result command_id="[^"]+" event_type="item.motion-tween-applied"/ && line ~ /status="committed"/ {
      if (match(line, /command_id="[^"]+"/)) {
        id = substr(line, RSTART + 12, RLENGTH - 13)
      }
      if (match(line, /committed_revision="[0-9]+"/)) {
        rev = substr(line, RSTART, RLENGTH)
        gsub(/[^0-9]/, "", rev)
      }
      if (id != "" && rev != "") {
        last_id = id
        last_rev = rev
      }
    }
    END {
      if (last_id != "") {
        print last_id " " last_rev
      }
    }
  ' "$file"
}

extract_svg_tween_cmd() {
  local file="$1"
  awk '
    {
      line = $0
      gsub("\\\\\"", "\"", line)
    }
    line ~ /<command_result command_id="[^"]+" event_type="item.tween-updated"/ && line ~ /status="committed"/ {
      in_result = 1
      cmd = ""
      if (match(line, /command_id="[^"]+"/)) {
        cmd = substr(line, RSTART + 12, RLENGTH - 13)
      }
      if (match(line, /committed_revision="[0-9]+"/)) {
        rev = substr(line, RSTART, RLENGTH)
        gsub(/[^0-9]/, "", rev)
      } else {
        rev = ""
      }
      if (line ~ /objectType id="4"/) {
        last_svg_cmd = cmd
        last_svg_rev = rev
      }
      next
    }
    in_result {
      if (line ~ /objectType id="4"/) {
        last_svg_cmd = cmd
        if (rev != "") {
          last_svg_rev = rev
        }
      }
      if (line ~ /<\/command_result>/) {
        in_result = 0
      }
    }
    END {
      if (last_svg_cmd != "") {
        print last_svg_cmd " " last_svg_rev
      }
    }
  ' "$file"
}

line_no() {
  local needle="$1"
  local file="$2"
  awk -v needle="$needle" 'index($0, needle) { print NR; exit }' "$file"
}

has_create_frame_after_apply() {
  local cmd_id="$1"
  local file="$2"
  awk -v cmd="$cmd_id" '
    index($0, "command: \"" cmd "\" action: 37") { in_apply = 1; next }
    in_apply && /\[TupLayer::createFrame\(\)\] - index ->/ { found = 1 }
    in_apply && /\[TupProjectManager::emitResponse\(\)\] - response->action\(\) -> 37/ {
      print found ? "yes" : "no"
      exit
    }
    END {
      if (!found && !in_apply) {
        print "no"
      }
    }
  ' "$file"
}

check_no_failure_for_cmd() {
  local cmd_id="$1"
  local file="$2"
  if grep -F "$cmd_id" "$file" | grep -Eq 'status="rejected"|status=\\"rejected\\"|execution_failed|Error: "[^"]+"|Error: \\"[^\\"]+\\"'; then
    return 1
  fi
  return 0
}

read -r NATIVE_CMD NATIVE_REV <<<"$(extract_native_motion_cmd "${CLIENT_A_LOG}")"
[[ -n "${NATIVE_CMD:-}" ]] || fail "No committed native motion apply found in ${CLIENT_A_LOG}"

read -r SVG_CMD SVG_REV <<<"$(extract_svg_tween_cmd "${CLIENT_A_LOG}")"
[[ -n "${SVG_CMD:-}" ]] || fail "No committed SVG tween update found in ${CLIENT_A_LOG}"

# Validate native apply on server and replica client.
grep -F "Command durably committed: \"${NATIVE_CMD}\"" "${SERVER_LOG}" | grep -F 'Type: "item.motion-tween-applied"' >/dev/null \
  || fail "Server missing durable commit for native command ${NATIVE_CMD}"

grep -F "Sending result for command: \"${NATIVE_CMD}\" Status: 0" "${SERVER_LOG}" >/dev/null \
  || fail "Server missing Status: 0 for native command ${NATIVE_CMD}"

grep -F "Command: \"${NATIVE_CMD}\"" "${CLIENT_B_LOG}" | grep -F 'Type: "item.motion-tween-applied"' >/dev/null \
  || fail "Client B missing authoritative native apply for command ${NATIVE_CMD}"

# Validate expected frame materialization around local apply.
[[ "$(has_create_frame_after_apply "${NATIVE_CMD}" "${CLIENT_A_LOG}")" == "yes" ]] \
  || fail "No createFrame sequence detected after native apply command ${NATIVE_CMD}"

# Validate SVG tween update on server and replica client.
grep -F "Command durably committed: \"${SVG_CMD}\"" "${SERVER_LOG}" | grep -F 'Type: "item.tween-updated"' >/dev/null \
  || fail "Server missing durable commit for SVG tween command ${SVG_CMD}"

grep -F "Sending result for command: \"${SVG_CMD}\" Status: 0" "${SERVER_LOG}" >/dev/null \
  || fail "Server missing Status: 0 for SVG tween command ${SVG_CMD}"

grep -F "Command: \"${SVG_CMD}\"" "${CLIENT_B_LOG}" | grep -F 'Type: "item.tween-updated"' >/dev/null \
  || fail "Client B missing authoritative SVG tween event for command ${SVG_CMD}"

# Sanity checks for failures tied to selected commands.
check_no_failure_for_cmd "${NATIVE_CMD}" "${CLIENT_A_LOG}" || fail "Client A reports failure for native command ${NATIVE_CMD}"
check_no_failure_for_cmd "${NATIVE_CMD}" "${SERVER_LOG}" || fail "Server reports failure for native command ${NATIVE_CMD}"
check_no_failure_for_cmd "${SVG_CMD}" "${CLIENT_A_LOG}" || fail "Client A reports failure for SVG command ${SVG_CMD}"
check_no_failure_for_cmd "${SVG_CMD}" "${SERVER_LOG}" || fail "Server reports failure for SVG command ${SVG_CMD}"

echo "PASS: Motion tween smoke check"
echo "  Native apply command : ${NATIVE_CMD} (revision ${NATIVE_REV:-unknown})"
echo "  SVG tween command    : ${SVG_CMD} (revision ${SVG_REV:-unknown})"
echo "  Client A log         : ${CLIENT_A_LOG}"
echo "  Client B log         : ${CLIENT_B_LOG}"
echo "  Server log           : ${SERVER_LOG}"
