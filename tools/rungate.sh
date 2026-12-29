#!/bin/sh
# rungate.sh [NAME...]: the gate (CLAUDE.md, "What verify means here"): make clean, then the gate's targets.
#
#     sh tools/rungate.sh                      every target, from clean: the whole gate (the same as `all`)
#     sh tools/rungate.sh hostunit oocheck     these, from clean, with what they need
#
# It is the command of the gate's job on the fleet's Actions runner (.gitea/workflows/gate.yaml; docs/BUILD.md,
# "On the runner"), where the names come from `forge.py gate start ... --args "NAME..."`, and it runs the same at
# a desk that has the SDK, the game data and Docker.
#
# A NAME is one of the gate's make targets,
#     goldens golddump refshots refframes host hostunit hosttest oocheck enumcheck audit16 test
# or a group: `reference` (the reference's four runs: goldens golddump refshots refframes) or `all` (every
# target; alone). Which names a changed path needs is CLAUDE.md's map; it is read at a desk, where the branch's
# history is, since a job's clone is one commit. A name that is none of these is an error before anything runs.
#
# What a named target needs of the reference's runs is added, and said: hostunit and test need goldens; hosttest
# needs all four. At a desk the runs come from the reference cache when their inputs are unchanged; a job keeps
# nothing from an earlier run, so there they are made each time. The targets run in the gate's own order, in one
# make. The `time start` and `time end` lines are the run's own clock, which the gate's time is read from.
set -u
GATE="goldens golddump refshots refframes host hostunit hosttest oocheck enumcheck audit16 test"
REFERENCE="goldens golddump refshots refframes"
cd "$(dirname "$0")/.." || exit 2

want=""
for n in "$@"; do
    case " $GATE reference all " in
    *" $n "*) ;;
    *) echo "gate: '$n' is no name of the gate's: nothing was run. The names: $GATE; reference (the first four); all" >&2
       exit 2 ;;
    esac
    want="$want $n"
done
case " $want " in
*" all "*) [ $# -eq 1 ] || { echo "gate: 'all' is every target, and goes alone: nothing was run" >&2; exit 2; }
    want="" ;;
esac
if [ -z "$want" ]; then
    targets=$GATE
    echo "gate: the whole gate"
else
    has () { case " $want " in *" $1 "*) return 0 ;; esac; return 1; }
    ! has reference || want="$want $REFERENCE"
    if has hosttest; then
        for t in $REFERENCE; do
            has "$t" || { echo "gate: hosttest compares with the reference's four runs: $t is added"; want="$want $t"; }
        done
    fi
    if has hostunit || has test; then
        has goldens || { echo "gate: hostunit and test compare with the goldens: goldens is added"; want="$want goldens"; }
    fi
    targets=""
    for t in $GATE; do
        ! has "$t" || targets="$targets $t"
    done
    targets=${targets# }
    echo "gate: the names given: $*"
fi
echo "gate: make clean, then make $targets"
echo "time start $(date -u +%T)"
make clean && make $targets
e=$?
echo "time end $(date -u +%T)"
exit $e
