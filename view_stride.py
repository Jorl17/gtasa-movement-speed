"""Draw CJ's sprint with and without longer steps, with the same code as the add-on, and measure how far the feet slide.

    python view_stride.py <folder of the game> <output> [--anim sprint_civi] [--longer 1.2] [--calmer 0.3] [--faster 1]

An animation that starts with "dl:" is a recording of Dynamic Locomotion. An output that ends with .npz has the bones of every
frame, for make_page.py."""
import argparse, ctypes, os, sys
import numpy as np
from PIL import Image, ImageDraw
ap = argparse.ArgumentParser()
ap.add_argument('game'); ap.add_argument('out'); ap.add_argument('--anim', default='sprint_civi'); ap.add_argument('--view', default='side')
ap.add_argument('--longer', type=float, default=1.2); ap.add_argument('--calmer', type=float, default=0.3); ap.add_argument('--faster', type=float, default=1)
ap.add_argument('--frames', type=int, default=8); ap.add_argument('--size', type=int, default=260)
o = ap.parse_args()
HERE = os.path.dirname(os.path.abspath(__file__)); reach = os.path.join(HERE, '..', 'weapon-reach')
source = open(os.path.join(reach, 'viewer.py')).read().split('\nARM = [22')[0]
DL = o.anim.startswith('dl:')
sys.argv = ['viewer.py', o.game, o.out, 'ak47', '--anim', 'sprint_civi' if DL else o.anim]; V = {'__file__': os.path.join(reach, 'viewer.py')}; exec(source, V)
core = ctypes.CDLL(os.path.join(HERE, 'stride_core.dll')); order = V['order']
at = order.index
bones = (ctypes.c_int * 19)(*[at(i) for i in (41, 42, 43, 44, 51, 52, 53, 54, 32, 33, 34, 35, 36, 22, 23, 24, 25, 26, 3)])
state = (ctypes.c_float * (2 + 16 * 4))(); DT = 1 / 60; shots = []
if DL:
    from dl_clip import BONES, Recordings
    clip, speed = Recordings(o.game + '/modloader/DynamicLocomotion/male.dldb').clip(o.anim[3:]); length = 0.5 / o.faster
    def pose(_, t):
        f = (t * 30) % (len(clip) - 1); i = int(f); u = f - i; a, b = clip['rot'][i].astype(float), clip['rot'][i + 1].astype(float)
        b = np.where((a * b).sum(1)[:, None] < 0, -b, b); q = dict(zip(BONES, a * (1 - u) + b * u)); world = {}
        for k, (m, parent) in enumerate(V['frames']):
            m = m.copy(); ident = V['ids'].get(k)
            if ident in q: m[:3, :3] = V['rotation'](q[ident])
            elif parent < 0: m = np.eye(4)
            if ident == 0: m[3, :3] = clip['pos'][i] * (1 - u) + clip['pos'][i + 1] * u
            world[k] = m @ world[parent] if parent >= 0 else m
        return {V['ids'][k]: w for k, w in world.items() if k in V['ids']}
    n = int((len(clip) - 1) / 30 / o.faster / DT) - 1
else:
    pose, A = V['pose'], V['anims'][o.anim]; root = A[0]; length = root[-1][0]
    speed = np.linalg.norm((root[-1][2] - root[0][2])[:2]) / length; n = int(round(3 * length / DT))
for k in range(n):
    P = pose(o.anim, k * DT * o.faster); M = (ctypes.c_float * (16 * len(order)))(*np.concatenate([np.asarray(P[i], np.float32).ravel() for i in order]))
    core.stride(M, len(order), bones, (ctypes.c_float * 3)(0, 1, 0), ctypes.c_float(o.longer), ctypes.c_float(o.calmer), state, ctypes.c_float(DT))
    Q = np.array(M[:]).reshape(-1, 4, 4); Q[:, :, 3] = [0, 0, 0, 1]; shots.append((P, {i: Q[j] for j, i in enumerate(order)}))
def slide(which, factor):
    out = []
    for a, b in zip(shots[n // 3:], shots[n // 3 + 1:]):
        a, b = a[which], b[which]; f = min((44, 54), key=lambda i: b[i][3, 2])
        if b[f][3, 2] < min(s[which][i][3, 2] for s in shots for i in (44, 54)) + 0.03: out.append((b[f][3, 1] - a[f][3, 1]) / DT + speed * o.faster * factor)
    return np.array(out)
def spread(which): return max(abs(s[which][43][3, 1] - s[which][53][3, 1]) for s in shots[n // 3:])
def swing(which): z = [s[which][i][3, 2] - s[which][3][3, 2] for s in shots[n // 3:] for i in (24,)]; return max(z) - min(z)
print('%s %.2f m/s, %.2f times longer, %.2f times faster: %.2f m/s' % (o.anim, speed, o.longer, o.faster, speed * o.longer * o.faster))
for name, w, f in (('before', 0, 1), ('after', 1, o.longer)):
    d = slide(w, f); print('  %-6s feet slide %.2f m/s (median), step %.2f m, right hand goes up and down %.2f m' % (name, np.median(np.abs(d)) if len(d) else -1, spread(w), swing(w)))
jumps = [max(np.linalg.norm((b[1][i] - a[1][i])[3, :3]) for i in order) for a, b in zip(shots[2:], shots[3:])]; print('  biggest move of a bone in one frame %.3f m, before %.3f m' % (max(jumps), max(max(np.linalg.norm((b[0][i] - a[0][i])[3, :3]) for i in order) for a, b in zip(shots[2:], shots[3:]))))
if o.out.endswith('.npz'):
    np.savez_compressed(o.out, bones=np.array([[b[1][i][:, :3] for i in order] for b in shots], np.float32), speed=speed * o.faster * o.longer); raise SystemExit
S = o.size; sheet = Image.new('RGB', (S * o.frames, S * 2)); per = int(length / DT)
def mesh(P):
    for v, tri, (idx, wt, inv) in V['geos']:
        M = np.array([inv[j] @ P[order[j]] for j in range(len(inv))]); H = np.c_[v, np.ones(len(v))]
        yield np.einsum('ij,ikjl,ik->il', H, M[idx], wt) + [0, 0, 0.05, 0], tri, (190, 150, 120)
for c in range(o.frames):
    for r in (0, 1): sheet.paste(Image.fromarray(V['draw'](list(mesh({i: m * 1.0 for i, m in shots[2 * per + c * per // o.frames][r].items()})), o.view, S)), (S * c, S * r))
sheet.save(o.out)
