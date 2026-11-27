import sys, re
sys.stdout.reconfigure(encoding="utf-8")
src = open("dsllib.py", encoding="utf-8").read() + open("wlib.py", encoding="utf-8").read() + open(sys.argv[1], encoding="utf-8").read()
src = src.replace("def run():", "def _run_disabled():")
g = {"execute_tool": lambda *a: None}
exec(src, g)
for item in g[sys.argv[2]]:
    name, gen = item[0], item[-1]
    code = gen()
    depth = 0; ins = False; minimum = 0
    for ch in code:
        if ch == '"': ins = not ins
        elif not ins and ch == "(": depth += 1
        elif not ins and ch == ")": depth -= 1
        minimum = min(minimum, depth)
    print(name, "depth", depth, "min", minimum, "len", len(code))
