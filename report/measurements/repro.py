import ctypes
import os
import time
import FreeCAD as App
import Import

print('version:', App.Version(), 'module:', Import.__file__, flush=True)
print('OCCT:', next(x.split()[-1] for x in open('/proc/self/maps') if '/libTKXCAF.so' in x), flush=True)
doc = App.newDocument('EixoY')
t0 = time.perf_counter()
colors = Import.insert('/tmp/occt-eixoy.N4mtXf/EixoY.STEP', doc.Name, merge=False, useLinkGroup=False)
t1 = time.perf_counter()
print(f'insert={t1-t0:.4f}s objects={len(doc.Objects)} color_lists={len(colors or [])}', flush=True)
if os.getenv('LD_PRELOAD'):
    ctypes.CDLL(None).report_search()
doc.recompute()
print(f'recompute={time.perf_counter()-t1:.4f}s', flush=True)
App.closeDocument(doc.Name)
