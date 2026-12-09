import math
import subprocess

def evaluate(source):
    result = subprocess.run(["build/kaleidoscope"], input=source, text=True,
                            capture_output=True, check=True)
    assert not result.stderr, result.stderr
    return [float(line.removeprefix("=> ")) for line in result.stdout.splitlines()]

for body, names, point, expected in [
    ("x*x*x", ["x"], [2], [12]),
    ("x*y+x+y", ["x", "y"], [3, 4], [5, 4]),
    ("x*x*x+2*x*x+x", ["x"], [1], [8]),
    ("-x*x-x", ["x"], [2], [-5]),
]:
    definition = f"def f({','.join(names)}) {body}\n"
    def call(values):
        return "f(" + ",".join(map(str, values)) + ")"
    for i, slope in enumerate(expected):
        plus, minus = point.copy(), point.copy()
        plus[i] += 1e-5
        minus[i] -= 1e-5
        selector = "grad" if i == 0 else f"grad({names[i]})"
        source = (definition + selector + " " + call(point) + "\n("
                  + call(plus) + "-" + call(minus) + ")/0.00002\n")
        ad, fd = evaluate(source)
        assert ad == slope and math.isclose(ad, fd, abs_tol=1e-6, rel_tol=0), (ad, fd)
for body in ["if x then x else 1", "for i=1,i<x in i"]:
    result = subprocess.run(["build/kaleidoscope"], input=f"def f(x) {body}\ngrad f(1)\n",
                            capture_output=True, text=True)
    assert "straight-line pure" in result.stderr, result.stderr
assert evaluate("def sq(x) x*x\ndef f(x) sq(sq(x))+sq(x)\ngrad f(2)\n") == [36]
