#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build an ephemeral snapshot without installing or saving any waypoint."""
import struct, sys, zipfile
routed = ['2fort','badlands','avanti','stowaway_l','well','dustbowl']
with zipfile.ZipFile(sys.argv[1]) as outer, open(sys.argv[2],'wb') as out:
    files = [n for n in outer.namelist() if n.lower().endswith('.fwp')]
    def short(path):
        return path.rsplit('/',1)[-1][:-4].lower()
    files.sort(key=lambda f: routed.index(short(f)) if short(f) in routed else -1)
    out.write(struct.pack('<i',len(files)))
    for file in files:
        data=outer.read(file)
        magic,v,_,count,_=struct.unpack_from('<8siii32s',data)
        assert magic.startswith(b'FoXBot') and v in (4,5) and 0<=count<=1024, file
        name=short(file)
        out.write(struct.pack('<32siii',name.encode()[:31],v,count,int(name in routed)))
        p=52
        if v==4:
            for i in range(count):
                flags,x,y,z=struct.unpack_from('<Ifff',data,p)
                out.write(struct.pack('<IB3xfff',flags&~0xff0000,(flags>>16)&255,x,y,z))
                p+=16
        else:
            out.write(data[p:p+20*count])
            p+=20*count
        q=p
        for i in range(count):
            n=struct.unpack_from('<h',data,q)[0]
            assert 0<=n<=1024,file
            q+=2
            assert all(0<=k<count for k in struct.unpack_from('<%dh'%n,data,q)),file
            q+=2*n
        if name in routed:
            out.write(data[p:q])
