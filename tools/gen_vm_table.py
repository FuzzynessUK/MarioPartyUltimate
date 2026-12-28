"""Writes src/patches/ultimate_vm_table.h from tools/vm_mp1.txt and vm_mp2.txt: what the other two games' events call in
their own engine, and what is called instead (src/src/game/ultimate_vm.cpp). A line: address, i (run it as it is), r (MP3's
function of that name) or s (a stand-in in src/patches/ultimate_vm.c), the name, how its arguments are measured."""
import re,os
os.chdir(os.path.join(os.path.dirname(__file__),'..'))
A={}
for s in open('src/syms/marioparty3.us.syms.toml').read().split('[[section]]')[1:]:
    sec=re.search(r'name = "(.*?)"',s)[1]
    for n,a in re.findall(r'name = "([^"]+)", vram = (0x\w+), size',s):
        if sec in('.entry','.main','.shared_board'): A[n]=a
def find(n):
    if n in A: return A[n]
    c=[a for m,a in A.items() if m.startswith(n+'_')]
    return c[0] if len(c)==1 else None
out=['// Made by tools/gen_vm_table.py from tools/vm_mp1.txt, vm_mp2.txt and vm_mp1_minigames.txt.','']; bad=0
for g in('mp1','mp2','mp1_minigames'):
    p=f'tools/vm_{g}.txt'
    if not os.path.exists(p): continue
    d={}
    for l in open(p):
        l=l.split('#')[0].split()
        if len(l)>1: o,_,x=l[0].rpartition(':'); d[int(x,16)|(int(o,16)<<24 if o else 0x80000000)]=l[1:] # 62:0f6660: a function of overlay 0x62
    out.append(f'const VmEntry sVm{g.capitalize().replace('_minigames','Mini')}[] = {{')
    for a,v in sorted(d.items()):
        if v[0]=='i':
            if 'mini' in g: out.append(f'    {{ 0x{a:08X}, (void*)0, 0 }},')
            continue
        how=int(v[2],16) if len(v)>2 else 0
        if v[0]=='r' and not find(v[1]): print('no',v[1]); bad=1; continue
        out.append(f'    {{ 0x{a:08X}, (void*){find(v[1]) if v[0]=="r" else v[1]}, 0x{how:X} }}, // {v[1]}')
    out.append('    { 0, 0, 0 },'); out.append('};')
open('src/patches/ultimate_vm_table.h','w').write('\n'.join(out)+'\n')
raise SystemExit(bad)
