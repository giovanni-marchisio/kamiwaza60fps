# Phase 3 — Item Double-Use: Diagnostic Runbook

Goal: capture the two calls that fire on a single item-button press, so we can
find the root cause and replace the `ITEM_GATE_MS = 1500` timer workaround with
a real fix.

No Windows machine needed — this runs on the existing Wine + pika setup.

---

## Background (what we know statically)

`FUN_140e099e0` (RVA `0xE099E0`) = **RemoveAtIndex(container, index)**:
- Removes the node at position `index` from a doubly-linked list of item pointers.
- Node layout: `{Prev@+0, Next@+8, item_ptr@+0x10}`.
- Container layout: `{sentinel@+0x10, head@+0x18, count@+0x20}`.
- Returns the removed `item_ptr` in `rax`.

It is called **indirectly** (its address is stored in `.rdata` at 5 locations, each
in a 4-function group). No direct `call` sites exist. So the caller loads a
function pointer and calls it.

The "double-use" bug: one button press → `RemoveAtIndex` fires twice → two items
consumed. The current workaround suppresses the second call within 1500 ms.

---

## Step 1 — Deploy the instrumented DLL

The instrumented build is already compiled:
```
dll/build/dwmapi.diag.dll
```

Replace the DLL in the test game folder (back up the tested one first):
```bash
cd /home/marcelo/Agent/kamiwaza-dll-plan
TESTDIR=test-Kamiwaza/Binaries/Win64
cp "$TESTDIR/dwmapi.dll" "$TESTDIR/dwmapi.dll.tested.bak"
cp dll/build/dwmapi.diag.dll "$TESTDIR/dwmapi.dll"
```

> The DLL is loaded by name (`dwmapi.dll`), so the instrumented file must be
> named `dwmapi.dll` in the game folder. The `.diag` suffix is only for the
> source build output.

## Step 2 — Reset the log (optional but clean)

```bash
rm -f wineprefix-test/drive_c/users/marcelo/AppData/Local/KamiwazaMod/dll.log
```

## Step 3 — Launch the game (Wine)

Use the same prefix / launch as the validated test (RE_NOTES.md §9):
```bash
cd /home/marcelo/Agent/kamiwaza-dll-plan
WINEDLLOVERRIDES="dwmapi=n,b" \
WINEPREFIX=$PWD/wineprefix-test \
wine64 test-Kamiwaza/Binaries/Win64/Kamiwaza.exe
```
(Adjust the exact wine invocation to match however the validated test was
launched — the key parts are `WINEPREFIX=wineprefix-test` and the
`WINEDLLOVERRIDES="dwmapi=n,b"` override.)

Wait for it to reach the menu / load a save that has at least 2 of the same
item in the inventory (so we can tell the two consumptions apart).

## Step 4 — Reproduce the bug

1. Open the inventory.
2. **Press the item-use button exactly once.**
3. Wait ~2 s (longer than the 1500 ms gate, so both calls are captured).
4. Close the game.

## Step 5 — Grab the log

```bash
cat wineprefix-test/drive_c/users/marcelo/AppData/Local/KamiwazaMod/dll.log
```

## What the log will look like

On a single button press we expect a pair like:

```
[HH:MM:SS] [INFO] [item-in]   t=<ms>  container=0x<ptr>  index=<i>  callerRVA=0x<rva1>
[HH:MM:SS] [INFO] [item-out]  t=<ms>  container=0x<ptr>  index=<i>  result=0x<itemA>
[HH:MM:SS] [INFO] [item-in]   t=<ms>  container=0x<ptr>  index=<i2> callerRVA=0x<rva2>
[HH:MM:SS] [INFO] [item-suppress] t=<ms>  container=0x<ptr>  index=<i2>  (within 1500 ms gate)
```

## How to read it (the diagnostics)

1. **Same container?** Compare the `container=` value in both `[item-in]` lines.
   - Same → it's the same inventory; the game is removing twice from one list.
   - Different → two different containers (unlikely, but informative).

2. **Same index?** Compare `index=` in both lines.
   - If call 1 removes index `i`, the list shifts left. A second call with the
     *same* index `i` would then remove the item that was at `i+1` (the wrong
     item). A second call with a *recomputed* index means the caller re-derived
     the position.

3. **Same caller?** Compare `callerRVA=` in both lines. **This is the key.**
   - Same `callerRVA` → one code path calls the remover twice (the bug is in
     that caller — probably an input/action handler that processes the press
     twice at 60 FPS).
   - Different `callerRVA` → two separate code paths each call it once (the bug
     is that both paths fire; find which one is spurious).

4. **Return values.** `result=` in the `[item-out]` line is the removed
   `item_ptr`. Two different non-zero results = two distinct items consumed.

## Step 6 — Send back

Paste the `dll.log` contents (and note how many items were actually consumed in
the inventory UI) back to the agent. From the callerRVA + index + return values
we can pin the root cause and implement the real fix, then remove the gate.

---

## Rollback (restore tested DLL)

```bash
cd /home/marcelo/Agent/kamiwaza-dll-plan/test-Kamiwaza/Binaries/Win64
mv dwmapi.dll.tested.bak dwmapi.dll
```

## Notes / caveats

- The instrumented hook still applies the gate, so the game behaves the same as
  the tested version during capture (no extra item loss).
- `__builtin_return_address(0)` inside the hook returns the return-address that
  the *original caller* pushed (MinHook enters via `jmp`, preserving the stack).
  So `callerRVA` is the address just after the caller's `call` instruction.
- If `callerRVA` lands in a region that is not obviously a function start, it is
  the call-site (next instruction after `call`), which is normal.
