"""Search statement orders until a function matches (hill climbing).

    python -I tools/reorder.py FILE.c "START MARKER" "END MARKER" ROM_OFF SIZE [TRIES] [SEED]

Takes the non-blank lines between the two markers in FILE.c, and keeps swapping or moving
one at a time, keeping any order that scores no worse (tools/try_match.sh's count).
FILE.c is never changed: tries go to FILE.try.c and the best order to FILE.best.c.
Each try takes about half a second. Run it from Git Bash in the repo root, as
MSYS_NO_PATHCONV=1 python -I tools/reorder.py ... (otherwise "// X" markers lose a slash).
Use it when the code is right and only store order or register choice is off.
"""
import random, re, subprocess, sys
from pathlib import Path

BASH = "C:/Program Files/Git/bin/bash.exe"   # plain "bash" is WSL's on this machine

def main():
    src, start, end, off, size = sys.argv[1:6]
    tries = int(sys.argv[6]) if len(sys.argv) > 6 else 300
    random.seed(int(sys.argv[7]) if len(sys.argv) > 7 else 1)
    path = Path(src)
    base = path.read_text(encoding="utf-8")
    a = base.index(start) + len(start)
    b = base.index(end, a)
    lines = [l for l in base[a:b].split("\n") if l.strip()]
    trial = path.with_suffix(".try.c")
    best_path = path.with_suffix(".best.c")

    def build(order):
        return base[:a] + "\n" + "\n".join(order) + "\n" + base[b:]

    def score(order):
        trial.write_text(build(order), encoding="utf-8", newline="\n")
        r = subprocess.run([BASH, "tools/try_match.sh", trial.as_posix(), off, size],
                           capture_output=True, text=True)
        m = re.search(r"(\d+) of \d+ instructions differ", r.stdout)
        return int(m.group(1)) if m else 10**6

    best = lines[:]
    best_score = score(best)
    print("start", best_score, flush=True)
    for i in range(tries):
        if best_score == 0 or len(best) < 2:
            break
        cand = best[:]
        x, y = random.sample(range(len(cand)), 2)
        if random.random() < 0.5:
            cand[x], cand[y] = cand[y], cand[x]
        else:
            cand.insert(y, cand.pop(x))
        s = score(cand)
        if s <= best_score:
            if s < best_score:
                print(i, s, flush=True)
            best, best_score = cand, s
    best_path.write_text(build(best), encoding="utf-8", newline="\n")
    trial.unlink(missing_ok=True)
    print("final", best_score, "->", best_path)

if __name__ == "__main__":
    main()
