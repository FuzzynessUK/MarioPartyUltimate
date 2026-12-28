"""ram_models.py RAM.bin [min faces]: MP2's live 3D models in a memory dump (MPU_DUMP_RAM): object list, counts, material and texture lists"""
import struct,sys
b=open(sys.argv[1],"rb").read(); lo=int(sys.argv[2]) if len(sys.argv)>2 else 0
w=lambda a: struct.unpack(">I",b[a&0x7FFFFF:(a&0x7FFFFF)+4])[0]
h=lambda a: struct.unpack(">h",b[a&0x7FFFFF:(a&0x7FFFFF)+2])[0]
def s(a):
    a&=0x7FFFFF; e=b.find(b"\0",a,a+24); return b[a:e].decode("latin1") if e>=0 else "?"
T=w(0x800FC834)
for i in range(0x80):
    o=T+i*0xC0; m=w(o+0x64)
    if not 0x80000000<m<0x80800000: continue
    n=[h(m+k) for k in (0x10,0x12,0x14,0x16,0x1E)]
    if n[1]<lo: continue
    mats=w(m+0x8C); tl=w(m+0x88)
    mm=[b[(mats&0x7FFFFF)+14*k+1:(mats&0x7FFFFF)+14*k+4].hex() for k in range(min(n[4],9))] if 0x80000000<mats<0x80800000 and n[4]>0 else []
    names=[s(w(tl+16*k+0xC)) if 0x80000000<w(tl+16*k+0xC)<0x80800000 else "-" for k in range(max(0,min(n[1],20)))] if 0x80000000<tl<0x80800000 else []
    print(i,hex(m),"tag",h(m+0xE),"n",n,"mats",hex(mats),mm,names)
