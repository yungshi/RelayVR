from pathlib import Path
import struct
f=Path('D:/UnrealEngine/UE_5.7/UE_5.7/Engine/Content/Slate/Fonts/DroidSansFallback.ttf').read_bytes()
def r(p,t='H'):return struct.unpack_from('>'+t,f,p)[0]
c=next(r(i+8,'I') for i in range(12,12+16*r(4),16) if f[i:i+4]==b'cmap')
chars=set(ord(a) for file in Path('updated').rglob('*.cpp') for a in file.read_text(encoding='utf8') if '가'<=a<='힣')
seen=set()
for k in range(r(c+2)):
 o=c+r(c+8+8*k,'I')
 if r(o)!=4:continue
 n=r(o+6)//2
 for i in range(n):
  pos=o+14+2*i
  a,b,delta,off=r(pos+2*n+2),r(pos),r(pos+4*n+2),r(pos+6*n+2)
  for ch in chars:
   if a<=ch<=b and (r(pos+6*n+2+off+2*(ch-a)) if off else (ch+delta)%65536):seen.add(ch)
print(len(chars),len(seen))
assert len(chars)>100 and chars==seen
