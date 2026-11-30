# Motion Tween Smoke Test (Manual + Log Validation)

This is a lightweight regression check for the motion apply flow and SVG tween propagation.

## 1) Run the manual scenario

1. Start server and two desk clients connected to the same project.
2. In client A, create a fresh project (single frame on layer 0).
3. Add one native object and apply Motion Tweener with more steps than current frame count.
4. Add one SVG object and create/update a tween for it.
5. Save logs as:
- client A log: clientA_log.txt
- client B log: clientB_log.txt
- server log: server_log.txt

## 2) Run the validator script

From the desk repository root:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh
```

Optional explicit log paths:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /path/to/clientA_log.txt /path/to/clientB_log.txt /path/to/server_log.txt
```

SVG-focused validation:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /path/to/clientA_log.txt /path/to/clientB_log.txt /path/to/server_log.txt --require-svg
```

Note: `--require-svg` does not require native motion apply by default.
To require both SVG and native in the same run, add `--require-native`.

Strict mode (require frame creation right after native motion apply):

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /path/to/clientA_log.txt /path/to/clientB_log.txt /path/to/server_log.txt --strict-frame-creation
```

In strict mode, SVG validation is skipped by default (native frame-materialization focus).

To require SVG update in strict mode too:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /path/to/clientA_log.txt /path/to/clientB_log.txt /path/to/server_log.txt --strict-frame-creation --require-svg
```

To explicitly skip SVG validation in any mode:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /path/to/clientA_log.txt /path/to/clientB_log.txt /path/to/server_log.txt --no-require-svg
```

Or with environment variable:

```bash
MOTION_STRICT_FRAME_CREATION=1 bash tools/sqa/linux/motion_tween_smoke_check.sh
```

## 3) Expected result

- PASS output with command IDs for:
  - latest committed native motion apply (item.motion-tween-applied)
  - latest committed SVG tween update (item.tween-updated)
- Script verifies:
  - server durable commit + Status: 0
  - client B authoritative replay
  - frame creation sequence after native apply (strict mode only)
  - no rejected/execution_failed markers for selected commands
