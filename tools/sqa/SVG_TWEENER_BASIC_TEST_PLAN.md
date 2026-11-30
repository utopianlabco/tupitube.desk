# SVG Tweener Basic SQA Plan

## Goal
Validate the basic behavior of tweeners with SVG objects in collaborative mode.

## Scope
- Basic manual checks only (not exhaustive).
- Focus on stability and expected synchronization.
- Coloring tweener is excluded (by product design).

## Test Environment
- One server instance.
- Two desk clients (Client A and Client B).
- Shared project/session.
- Logs enabled and saved as:
  - clientA_log.txt
  - clientB_log.txt
  - server_log.txt

## Pre-Test Setup
1. Start server.
2. Start Client A and Client B and join the same project.
3. Create a fresh project with one scene, one layer, frame 0.
4. Import one SVG object.

## Basic Test Cases

### TC-01: SVG tween create/update
1. In Client A, create a tween for the SVG object.
2. Modify the tween path or tween parameters once.
3. Check Client B updates automatically.

Expected:
- Client A shows tween created/updated.
- Client B reflects same tween update.
- Server commits update successfully.

Pass/Fail:
- Pass if tween is visible and synchronized on both clients with no error popups.
- Fail if tween disappears, diverges, or does not sync.

### TC-02: Motion apply on native object (frame extension)
1. Add one native (non-SVG) object to the same project.
2. Ensure only frame 0 exists for its layer.
3. Apply Motion Tweener with steps greater than current frame count (example: 10).

Expected:
- Missing frames are created.
- Tween is applied.
- Timeline remains consistent on both clients.

Pass/Fail:
- Pass if new frames appear and object tween is synced.
- Fail if required frames are not created.

### TC-03: SVG tween sync persistence
1. Save project after SVG tween update.
2. Reopen project on both clients.
3. Verify SVG tween is still present and consistent.

Expected:
- Tween data persists after reopen.
- Both clients show same SVG tween state.

Pass/Fail:
- Pass if tween remains intact and synchronized.
- Fail if tween is missing or altered unexpectedly.

### TC-04: Basic undo/redo for SVG tween update
1. In Client A, change SVG tween once.
2. Undo change.
3. Redo change.
4. Observe Client B.

Expected:
- Undo restores previous tween state.
- Redo reapplies changed tween state.
- Client B follows both transitions.

Pass/Fail:
- Pass if both undo and redo are reflected on both clients.
- Fail if states diverge or one client gets stuck.

## Log Validation Step
Run the smoke checker after each test cycle:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /home/xtingray/tupitube/sources/tupitube.desk/clientA_log.txt /home/xtingray/tupitube/sources/tupitube.desk/clientB_log.txt /home/xtingray/tupitube/sources/tupitube.server/server_log.txt --require-svg
```

Optional strict native frame-creation check:

```bash
bash tools/sqa/linux/motion_tween_smoke_check.sh /home/xtingray/tupitube/sources/tupitube.desk/clientA_log.txt /home/xtingray/tupitube/sources/tupitube.desk/clientB_log.txt /home/xtingray/tupitube/sources/tupitube.server/server_log.txt --strict-frame-creation
```

## Exit Criteria
- All 4 basic test cases pass.
- Smoke checker returns PASS with --require-svg.
- No blocking regression in synchronization, persistence, or frame creation.
