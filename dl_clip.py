"""Read one recording of Dynamic Locomotion (male.dldb, version 3) as poses of CJ's skeleton."""
import struct, numpy as np
BONES = [0, 1, 2, 3, 4, 5, 31, 32, 33, 34, 35, 36, 21, 22, 23, 24, 25, 26, 51, 52, 53, 54, 41, 42, 43, 44]
FRAME = np.dtype([('rot', '<i2', (26, 4)), ('pos', '<f4', 3), ('root', '<f4', 4), ('features', '<f4', 27)])
class Recordings:
    def __init__(self, path):
        self.b = open(path, 'rb').read(); self.count = struct.unpack_from('<I', self.b, 16)[0]
        self.data = np.frombuffer(self.b, FRAME, self.count, len(self.b) - self.count * FRAME.itemsize)
    def clip(self, name):
        i = self.b.index(name.encode() + b'\0'); _, first, count, speed = struct.unpack_from('<IIIf', self.b, i + len(name) + 1)
        return self.data[first:first + count], speed
