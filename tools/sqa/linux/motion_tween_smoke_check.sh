#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESK_ROOT="$(cd "${SCRIPT_DIR}/../../.." && pwd)"
DEFAULT_CLIENT_A="${DESK_ROOT}/clientA_log.txt"
DEFAULT_CLIENT_B="${DESK_ROOT}/clientB_log.txt"
DEFAULT_SERVER="$(cd "${DESK_ROOT}/../tupitube.server" && pwd)/server_log.txt"

CLIENT_A_LOG="${1:-${DEFAULT_CLIENT_A}}"
CLIENT_B_LOG="${2:-${DEFAULT_CLIENT_B}}"
SERVER_LOG="${3:-${DEFAULT_SERVER}}"

STRICT_FRAME_CREATION="${MOTION_STRICT_FRAME_CREATION:-0}"
REQUIRE_SVG_UPDATE="${MOTION_REQUIRE_SVG_UPDATE:-1}"
REQUIRE_NATIVE_APPLY="${MOTION_REQUIRE_NATIVE_APPLY:-1}"
CLI_SVG_FLAG_SET=0
CLI_NATIVE_FLAG_SET=0
for arg in "$@"; do
  if [[ "$arg" == "--strict-frame-creation" ]]; then
    STRICT_FRAME_CREATION="1"
  elif [[ "$arg" == "--no-require-svg" ]]; then
    REQUIRE_SVG_UPDATE="0"
    CLI_SVG_FLAG_SET=1
  elif [[ "$arg" == "--require-svg" ]]; then
    REQUIRE_SVG_UPDATE="1"
    CLI_SVG_FLAG_SET=1
  elif [[ "$arg" == "--no-require-native" ]]; then
    REQUIRE_NATIVE_APPLY="0"
    CLI_NATIVE_FLAG_SET=1
  elif [[ "$arg" == "--require-native" ]]; then
    REQUIRE_NATIVE_APPLY="1"
    CLI_NATIVE_FLAG_SET=1
  fi
done

# Strict native frame checks are often run standalone, so SVG update is optional by default in strict mode.
if [[ "${STRICT_FRAME_CREATION}" == "1" && -z "${MOTION_REQUIRE_SVG_UPDATE:-}" && "${CLI_SVG_FLAG_SET}" == "0" ]]; then
  REQUIRE_SVG_UPDATE="0"
fi

# SVG-focused runs often do not include a native motion apply.
if [[ "${REQUIRE_SVG_UPDATE}" == "1" && "${STRICT_FRAME_CREATION}" != "1" && -z "${MOTION_REQUIRE_NATIVE_APPLY:-}" && "${CLI_NATIVE_FLAG_SET}" == "0" ]]; then
  REQUIRE_NATIVE_APPLY="0"
fi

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
    line ~ /<command_result/ && line ~ /event_type="item.motion-tween-applied"/ && line ~ /status="committed"/ && line ~ /command_id="[^"]+"/ {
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
    line ~ /event_type="item.tween-updated"/ && line ~ /caused_by="[^"]+"/ && line ~ /objectType id="4"/ {
      cmd = ""
      rev = ""
      if (match(line, /caused_by="[^"]+"/)) {
        cmd = substr(line, RSTART + 11, RLENGTH - 12)
      }
      if (match(line, /revision="[0-9]+"/)) {
        rev = substr(line, RSTART, RLENGTH)
        gsub(/[^0-9]/, "", rev)
      }
      if (cmd != "") {
        last_svg_cmd = cmd
        if (rev != "") {
          last_svg_rev = rev
        }
      }
    }

    # Fallback for log formats that omit objectType in the same line block.
    line ~ /<command_result/ && line ~ /event_type="item.tween-updated"/ && line ~ /status="committed"/ && line ~ /command_id="[^"]+"/ {
      cmd = ""
      rev = ""
      if (match(line, /command_id="[^"]+"/)) {
        cmd = substr(line, RSTART + 12, RLENGTH - 13)
      }
      if (match(line, /committed_revision="[0-9]+"/)) {
        rev = substr(line, RSTART, RLENGTH)
        gsub(/[^0-9]/, "", rev)
      }
      if (cmd != "") {
        last_tween_cmd = cmd
        if (rev != "") {
          last_tween_rev = rev
        }
      }
    }

    END {
      if (last_svg_cmd != "") {
        print last_svg_cmd " " last_svg_rev
      } else if (last_tween_cmd != "") {
        print last_tween_cmd " " last_tween_rev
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

client_has_event_for_cmd() {
  local cmd_id="$1"
  local event_type="$2"
  local file="$3"

  if grep -F "$cmd_id" "$file" | grep -F "$event_type" >/dev/null; then
    return 0
  fi

  return 1
}

read -r NATIVE_CMD NATIVE_REV <<<"$(extract_native_motion_cmd "${CLIENT_A_LOG}")"
if [[ -z "${NATIVE_CMD:-}" && "${REQUIRE_NATIVE_APPLY}" == "1" ]]; then
  fail "No committed native motion apply found in ${CLIENT_A_LOG}"
fi

read -r SVG_CMD SVG_REV <<<"$(extract_svg_tween_cmd "${CLIENT_A_LOG}")"
if [[ -z "${SVG_CMD:-}" && "${REQUIRE_SVG_UPDATE}" == "1" ]]; then
  fail "No committed SVG tween update found in ${CLIENT_A_LOG}"
fi

# Validate native apply on server and replica client.
if [[ -n "${NATIVE_CMD:-}" ]]; then
  grep -F "Command durably committed: \"${NATIVE_CMD}\"" "${SERVER_LOG}" | grep -F 'Type: "item.motion-tween-applied"' >/dev/null \
    || fail "Server missing durable commit for native command ${NATIVE_CMD}"

  grep -F "Sending result for command: \"${NATIVE_CMD}\" Status: 0" "${SERVER_LOG}" >/dev/null \
    || fail "Server missing Status: 0 for native command ${NATIVE_CMD}"

  client_has_event_for_cmd "${NATIVE_CMD}" "item.motion-tween-applied" "${CLIENT_B_LOG}" \
    || fail "Client B missing authoritative native apply for command ${NATIVE_CMD}"

  native_created_frames="$(has_create_frame_after_apply "${NATIVE_CMD}" "${CLIENT_A_LOG}")"
  if [[ "${native_created_frames}" != "yes" ]]; then
    if [[ "${STRICT_FRAME_CREATION}" == "1" ]]; then
      fail "No createFrame sequence detected after native apply command ${NATIVE_CMD}"
    fi
    echo "INFO: No createFrame sequence detected after native apply command ${NATIVE_CMD}. This is valid when ApplyMotionTween handled frame extension atomically, or when frames were already sufficient." >&2
  fi
elif [[ "${REQUIRE_NATIVE_APPLY}" == "0" ]]; then
  echo "INFO: Native motion apply validation disabled by configuration; skipping native check." >&2
fi

if [[ -n "${SVG_CMD:-}" ]]; then
  # Validate SVG tween update on server and replica client.
  grep -F "Command durably committed: \"${SVG_CMD}\"" "${SERVER_LOG}" | grep -F 'Type: "item.tween-updated"' >/dev/null \
    || fail "Server missing durable commit for SVG tween command ${SVG_CMD}"

  grep -F "Sending result for command: \"${SVG_CMD}\" Status: 0" "${SERVER_LOG}" >/dev/null \
    || fail "Server missing Status: 0 for SVG tween command ${SVG_CMD}"

  client_has_event_for_cmd "${SVG_CMD}" "item.tween-updated" "${CLIENT_B_LOG}" \
    || fail "Client B missing authoritative SVG tween event for command ${SVG_CMD}"
elif [[ "${REQUIRE_SVG_UPDATE}" == "0" ]]; then
  echo "INFO: SVG tween update validation disabled by configuration; skipping SVG check." >&2
fi

# Sanity checks for failures tied to selected commands.
if [[ -n "${NATIVE_CMD:-}" ]]; then
  check_no_failure_for_cmd "${NATIVE_CMD}" "${CLIENT_A_LOG}" || fail "Client A reports failure for native command ${NATIVE_CMD}"
  check_no_failure_for_cmd "${NATIVE_CMD}" "${SERVER_LOG}" || fail "Server reports failure for native command ${NATIVE_CMD}"
fi
if [[ -n "${SVG_CMD:-}" ]]; then
  check_no_failure_for_cmd "${SVG_CMD}" "${CLIENT_A_LOG}" || fail "Client A reports failure for SVG command ${SVG_CMD}"
  check_no_failure_for_cmd "${SVG_CMD}" "${SERVER_LOG}" || fail "Server reports failure for SVG command ${SVG_CMD}"
fi

echo "PASS: Motion tween smoke check"
if [[ -n "${NATIVE_CMD:-}" ]]; then
  echo "  Native apply command : ${NATIVE_CMD} (revision ${NATIVE_REV:-unknown})"
else
  echo "  Native apply command : not found (skipped)"
fi
if [[ -n "${SVG_CMD:-}" ]]; then
  echo "  SVG tween command    : ${SVG_CMD} (revision ${SVG_REV:-unknown})"
else
  echo "  SVG tween command    : not found (skipped)"
fi
echo "  Strict frame check   : ${STRICT_FRAME_CREATION}"
echo "  Require SVG update   : ${REQUIRE_SVG_UPDATE}"
echo "  Require native apply : ${REQUIRE_NATIVE_APPLY}"
echo "  Client A log         : ${CLIENT_A_LOG}"
echo "  Client B log         : ${CLIENT_B_LOG}"
echo "  Server log           : ${SERVER_LOG}"
