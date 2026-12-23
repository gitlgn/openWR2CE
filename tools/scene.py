# SPDX-License-Identifier: GPL-3.0-or-later
"""Reads the sceneries of World Racing 2 and checks that every byte of the main files is accounted for.
usage: python tools/scene.py <game folder> [scenery] [V1]"""
import struct, sys, os, glob, collections
import numpy as np

BLOCK = np.dtype([('x','<u2'),('z','<u2'),('poly','<i4'),('npoly','<i4'),('part','<i4'),('nparts','<i4'),('c','<f4',3),('r','<f4'),
                  ('obj','<i2'),('nobj','<i2'),('light','<i2'),('nlight','<i2'),('page','<i2'),('pad','<i2')])
PART = np.dtype([('poly','<i4'),('npoly','<i4'),('mat','<i4')])
MATERIAL = np.dtype([('tex','<u2',3),('mode','<u2'),('m','<f4',(3,2,4)),('crc','<u4',3)])
OBJECT = np.dtype([('name','S32'),('kind','<i4'),('p','<f4',3),('angle','<f4'),('size','<f4'),('m','<f4',9),('x1','<u2'),('shade','<u2'),('x5','<f4')])
VERTEX = np.dtype([('p','<f4',3),('n','u1',4),('uv','<f4',2),('blend','u1',3),('sun','u1'),('light','u1',4)])

def scenery(path):
    b = open(path + '.qad','rb').read(); o = 64; s = {}
    w,l,bx,bz,nb,parts = struct.unpack_from('<6i',b,0); ntex,nbump = struct.unpack_from('<2H',b,24)
    nkind,npoly,nmat,nobj,nground,ncolli = struct.unpack_from('<6i',b,28); nlight = struct.unpack_from('<H',b,52)[0]; nsound, = struct.unpack_from('<i',b,60)
    text = lambda n: [b[o+32*i:o+32*i+32].split(b'\0')[0].decode('latin1') for i in range(n)]
    s['size'] = (w,l,bx,bz); s['tex'] = text(ntex); o += 32*(ntex+nbump); s['kind'] = text(nkind); o += 32*nkind
    s['prop'] = [struct.unpack_from('<4H3i',b,o+116*i) for i in range(nkind)]; o += 116*nkind
    def arr(t,n):
        nonlocal o
        a = np.frombuffer(b,t,n,o); o += a.nbytes; return a
    s['block'] = arr(BLOCK,nb); s['colli'] = arr('<i4',16*nb); o += ncolli - 64*nb; s['part'] = arr(PART,parts)
    s['mat'] = arr(MATERIAL,nmat); s['obj'] = arr(OBJECT,nobj); o += 88*nlight + 156*nground + 512 + 68*nsound
    s['rest'] = len(b)-o; s['npoly'] = npoly
    v = open(path + '.vtx','rb').read(); s['page'] = np.frombuffer(v,'<i4',64); s['vtx'] = np.frombuffer(v,VERTEX,-1,256)
    i = open(path + '.idx','rb').read(); s['idx'] = np.frombuffer(i,'<u2',-1,4); s['nidx'] = struct.unpack_from('<i',i)[0]
    return s

if __name__ == '__main__':
    for f in sorted(glob.glob(f'{sys.argv[1]}/Scenarios/{sys.argv[2] if len(sys.argv)>2 else "*"}/{sys.argv[3] if len(sys.argv)>3 else "V?"}/*.qad')):
        s = scenery(f[:-4]); g = s['page'][:63]; m = s['mat']; b = s['block']; p = s['vtx']['p']
        top = max(int(s['idx'][3*x['poly']:3*(x['poly']+x['npoly'])].max(initial=0)) - int(g[x['page']]) for x in b if x['npoly'])
        order = np.array_equal(np.cumsum(np.r_[0,b['npoly'][:-1]]),b['poly'])
        print(os.path.basename(f), f'{f[-20:-4]}', s['size'], 'bytes left', s['rest'], 'polys', s['npoly'], s['nidx']//3, len(s['idx'])//3, int(s['part']['npoly'].sum()), 'vertices', int(g.sum()), len(s['vtx']),
              'pages', [int(x) for x in g if x], 'index over page', top, 'blocks in order', order, 'objects', len(s['obj']))
        print('   from', p.min(0), 'to', p.max(0), 'modes', dict(sorted(collections.Counter(int(m['mode'][x['mat']]) for x in s['part']).items())))
