BRAKE = 0.6
def F(r, ast):
    m = r * r + 0.15 * abs(r)
    return m if r >= 0 else -ast * m


def crash(T=60, inertia=1.0, rpmtime=3, revdelay=0, ast=0.6, vmax=11.32, target=-1.0):
    a0 = 1.83 / (T * inertia); u = 1.0; r = 1.0; t = 0; x = 0; hold = 0; dt = 0.05
    while u > 0 and t < 3000:
        if r > 0.0 or hold >= revdelay:
            r = max(target, r - dt / rpmtime)
            if r < 0 and hold < revdelay:
                r = 0.0
        if r == 0.0:
            hold += dt
        fr = F(r, ast) * ((1 - BRAKE * max(u, 0)) if r < 0 else 1)
        u += a0 * (fr - u * abs(u) - 0.15 * u) * dt
        x += u * vmax * dt; t += dt
    return t, x


def accel(T=60, inertia=1.0, rpmtime=3):
    a0 = 1.83 / (T * inertia); u = 0; r = 0; t = 0
    while u < 0.95 and t < 3000:
        r = min(1, r + 0.05 / rpmtime); u += a0 * (F(r, 0.6) - u * abs(u) - 0.15 * u) * 0.05; t += 0.05
    return t


def coast(T=60, inertia=1.0, vmax=11.32):
    a0 = 1.83 / (T * inertia); u = 1; t = 0; x = 0
    while u > 0.1 and t < 5000:
        u += a0 * (-u * abs(u) - 0.15 * u) * 0.05; x += u * vmax * 0.05; t += 0.05
    return t, x


for name, inert, rt, rd in [("casual", 1.0, 3, 0), ("standard", 2.2, 8, 8), ("real", 4.0, 15, 20)]:
    t, x = crash(inertia=inert, rpmtime=rt, revdelay=rd)
    ct, cx = coast(inertia=inert)
    print(name, "crash stop %.0fs %.0fm (%.1fL)" % (t, x, x / 300), "accel95 %.0fs" % accel(inertia=inert, rpmtime=rt),
          "coast to 10%% %.0fs %.0fm" % (ct, cx))
