"""mkstates.py < PREPROCESSED > oo2ref_states.c: list every statetype object id's code defines (as the compiler
sees it, after the preprocessor), sorted by name, so the golden checksum can number an actor's state the same way
in every build (oo2ref_golden.c).
"""
import re
import sys

names = sorted(set(re.findall(r"\bstatetype\s+(s_\w+)\s*=", sys.stdin.read())))
if not names:
    sys.exit("mkstates: no statetype definitions found")
out = ["/* Made by mkstates.py from id's source: do not edit. */", '#include "WL_DEF.H"', ""]
out += ["extern statetype %s;" % n for n in names]
out += ["", "statetype *__far oo2ref_statetab[] = {  /* far: the data segment is full */"]
out += ["\t&%s," % n for n in names]
out += ["};", "int oo2ref_nstates = %d;" % len(names), ""]
sys.stdout.write("\n".join(out))
