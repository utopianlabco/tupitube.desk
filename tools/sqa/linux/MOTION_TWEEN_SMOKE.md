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
bash tools/linux/motion_tween_smoke_check.sh
```

Optional explicit log paths:

```bash
bash tools/linux/motion_tween_smoke_check.sh /path/to/clientA_log.txt /path/to/clientB_log.txt /path/to/server_log.txt
```

## 3) Expected result

- PASS output with command IDs for:
  - latest committed native motion apply (item.motion-tween-applied)
  - latest committed SVG tween update (item.tween-updated)
- Script verifies:
  - server durable commit + Status: 0
  - client B authoritative replay
  - frame creation sequence after native apply
  - no rejected/execution_failed markers for selected commands
