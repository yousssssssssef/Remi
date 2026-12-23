"""Check sizes and paired mesh edges in the individual binary STL exports."""
import struct
from collections import Counter
from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree

directory = Path(__file__).resolve().parent
for name, target in [('fit-blank',(53,90,1.6)),('knob',(25,25,8)),('shell',(58.6,125.7,24.4))]:
    data=(directory/(name+'.stl')).read_bytes()
    total=struct.unpack_from('<I',data,80)[0]
    if len(data)!=84+50*total: raise ValueError(name+' STL length')
    edges=Counter()
    vertices=set()
    for t in struct.iter_unpack('<12fH',data[84:]):
        pts=[t[k:k+3] for k in (3,6,9)]
        vertices.update(pts)
        for a,b in zip(pts,pts[1:]+pts[:1]):
            edges[tuple(sorted((a,b)))]+=1
    dims=[round(max(a)-min(a),3) for a in zip(*vertices)]
    count=sum(k!=2 for k in edges.values())
    genus=(2-len(vertices)+len(edges)-total)//2
    print(name,dims,'mm',total,'facets,',count,'unpaired or nonmanifold edges, genus',genus)
    if count or any(abs(a-b)>.08 for a,b in zip(sorted(dims),sorted(target))):
        raise ValueError(name+' geometry')
    if name=='fit-blank' and genus!=99: raise ValueError('Expected 98 drills and one antenna opening')
with ZipFile(directory/'remi.3mf') as z:
    if z.testzip(): raise ValueError('Bad 3MF')
    m=ElementTree.fromstring(z.read('3D/3dmodel.model'))
    if len(m.findall('.//{*}item'))!=6: raise ValueError('Expected six printed parts')
    print('PASS 3MF archive, six parts')
