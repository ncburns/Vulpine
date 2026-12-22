#!/usr/bin/env python3
"""Extract a temporary test scene from a map ZIP or a GoldSrc BSP."""
import argparse, hashlib, re, struct, zipfile, pathlib
p=argparse.ArgumentParser()
p.add_argument('zip')
p.add_argument('output')
p.add_argument('waypoints')
args=p.parse_args()
is_bsp=pathlib.Path(args.zip).suffix.lower()=='.bsp'
generated=args.waypoints=='-'
if generated:
    bsp=pathlib.Path(args.zip).read_bytes()
elif is_bsp:
    bsp=pathlib.Path(args.zip).read_bytes()
    fwp=pathlib.Path(args.waypoints).read_bytes()
    print(pathlib.Path(args.zip).stem,hashlib.sha256(bsp).hexdigest(),hashlib.sha256(fwp).hexdigest())
else:
    # Match the BSP to the map recorded in the supplied waypoint file.
    fwp=pathlib.Path(args.waypoints).read_bytes()
    map_id=struct.unpack_from('<8siii32s',fwp)[4].split(b'\0')[0].lower()
    with zipfile.ZipFile(args.zip) as z:
        def read(suffix):
            names=[n for n in z.namelist() if pathlib.PurePosixPath(n).name.lower()==map_id.decode('ascii')+'.'+suffix]
            assert len(names)==1
            data=z.read(names[0])
            print(suffix,hashlib.sha256(data).hexdigest())
            return data
        bsp=read('bsp')
assert struct.unpack_from('<i',bsp)[0]==30
ls=[bsp[o:o+n] for o,n in struct.iter_unpack('<II',bsp[4:124])]
ents=[dict(re.findall(r'"([^"]*)"\s*"([^"]*)"',x)) for x in re.findall(r'\{([^{}]*)\}',ls[0].decode('latin1'))]
walls=[0]+[int(e['model'][1:]) for e in ents if e.get('classname')=='func_wall' and e['model'].startswith('*')]
models=list(struct.iter_unpack('<9f7i',ls[14]))
if not generated:
    mh,version,_,n,name=struct.unpack_from('<8siii32s',fwp)
    assert version==5 and mh.startswith(b'FoXBot') and 0<n<=1024
    if is_bsp:
        assert name.split(b'\0')[0].lower()==pathlib.Path(args.zip).stem.lower().encode()
    end=52+n*20
    for i in range(n):
        c=struct.unpack_from('<h',fwp,end)[0]
        assert 0<=c<=1024
        end+=2+c*2
out=pathlib.Path(args.output)
with out.open('wb') as f:
    if generated:
        n=0
        f.write(struct.pack('<i',len(bsp)))
        f.write(bsp)
    else:
        f.write(struct.pack('<i',n))
        f.write(fwp[52:end])
    def lump(raw,size):
        assert len(raw)%size==0
        f.write(struct.pack('<i',len(raw)//size))
        f.write(raw)
    lump(ls[1],20)
    lump(ls[5],24)
    lump(ls[10],28)
    lump(b''.join(struct.pack('<i',models[i][9]) for i in walls),4)
    lump(ls[9],8)
    lump(b"".join(struct.pack("<i",models[i][10]) for i in walls),4)
    if not generated:
        # Exercise the same spawn metadata parser as an authored server.
        lump(bsp,1)
print(n,'waypoints, world +',len(walls)-1,'fixed walls')
