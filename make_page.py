"""Make a page that plays two sprints next to each other in real time: python make_page.py <folder of the game> <page> <left.npz> <right.npz>"""
import base64, json, os, sys
import numpy as np
game, page, files = sys.argv[1], sys.argv[2], sys.argv[3:5]
reach = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'weapon-reach')
source = open(os.path.join(reach, 'viewer.py')).read().split('\nPLACES = {')[0].replace("anims = animations(", "anims = 0 and animations(")
sys.argv = ['viewer.py', game, page, 'x']; V = {'__file__': os.path.join(reach, 'viewer.py')}; exec(source, V)
code = lambda a, t: base64.b64encode(np.ascontiguousarray(a, t).tobytes()).decode()
P, I, W, T, base = [], [], [], [], 0
for v, tri, (idx, wt, inv) in V['geos']: P.append(v); I.append(idx); W.append(wt); T.append(tri + base); base += len(v)
inv = V['geos'][0][2][2]; clips = []
for f in files:
    z = np.load(f); M = np.concatenate([z['bones'], np.tile([[0], [0], [0], [1]], (*z['bones'].shape[:2], 1, 1))], 3)
    clips.append(dict(frames=len(M), speed=float(z['speed']), data=code((inv[None] @ M)[..., :3], 'f4')))
data = json.dumps(dict(bones=len(inv), pos=code(np.concatenate(P), 'f4'), idx=code(np.concatenate(I), 'u1'), wt=code(np.concatenate(W), 'f4'), tri=code(np.concatenate(T), 'u2'), clips=clips))
open(page, 'w', encoding='utf-8').write(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'page.html'), encoding='utf-8').read().replace('/*DATA*/', data))
print(page, os.path.getsize(page) // 1024, 'KB')
