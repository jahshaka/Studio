#!/usr/bin/env bash
#
# source.one_undo_push — EVERY SCENE COMMAND IS PUSHED THROUGH UndoService (STUDIO-HYGIENE-1 audit).
#
# WHY. UndoService::push is the spine: the edit gate, the hover preview's end, the script run's lazy macro and
# the PUSH COUNT that "unsaved changes" reads (UndoService::isDirty: a push moves it). A command pushed on the
# scene's QUndoStack directly moves none of them: after a save and an undo, a direct push lands at the saved
# index with the push count unchanged and the scene reads CLEAN though it lacks the undone edit — the close
# then does not ask. assets.createFolder and assets.moveToFolder did exactly that.
#
# THE RULE: no push on a stack (`<any>stack->push(` / `<any>Stack()->push(`, either case) under src/ but in
# services/undoservice.cpp. The material graph's own QUndoStack (src/modules/materials/graph/, and the effects page's
# activeStack() = EffectsPage::graphUndoStack(): its two exact statements only), its document's stack, not the scene's,
# is its own spine.
# THE CONTROL (TEST-ARCHIVE-1 T5): the same pattern must find the door's own push (UndoService::push's mStack->push):
# the pattern used to be `(undoStack|stack\(\))->push(`, which matched no line of the tree, the door's included - so
# a direct push spelled like the door's passed unseen.
#
# $1 = the repo root
set -u
ROOT="${1:?usage: one_undo_push.sh <source-root>}"
cd "$ROOT" || { echo "source.one_undo_push: no such root $ROOT"; exit 1; }
PUSH='[A-Za-z_]*[sS]tack(\(\))?[[:space:]]*->[[:space:]]*push[[:space:]]*\('
# ONE EXEMPTION OUTSIDE graph/, by FILE and EXACT STATEMENT (the way no_fixed_gi_volume.sh skips its lines): the effects
# page's two pushes onto its graph document's stack (activeStack() = EffectsPage::graphUndoStack()). Any other push in that
# file, or this statement anywhere else, still reds.
GRAPH_PAGE_PUSH='^src/modules/materials/effectspage\.cpp:[0-9]+:[[:space:]]*activeStack\(\)->push\(command\);$'
. "$(dirname "$0")/grep_control.sh"
grep_control source.one_undo_push "$PUSH" 1 src/services/undoservice.cpp || exit 1
hits=$(grep -rnE "$PUSH" src \
       | grep -vE '^src/services/undoservice\.cpp:|^src/modules/materials/graph/' \
       | grep -vE "$GRAPH_PAGE_PUSH" \
       | awk -F: '{ code = $0; sub(/^[^:]*:[^:]*:/, "", code); sub(/\/\/.*/, "", code);
                    if (code ~ /push[[:space:]]*\(/) print }' || true)
if [ -n "$hits" ]; then
    echo "source.one_undo_push: FAIL — a command pushed past UndoService"
    echo "$hits" | sed 's/^/    /'
    echo "    Push through UndoService::push (host.services->undo->push / services->undo->push)."
    exit 1
fi
echo "source.one_undo_push: ok — every scene command goes through UndoService::push"
exit 0
