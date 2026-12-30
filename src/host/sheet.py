import sys,glob,struct,zlib,array
f=sorted(glob.glob(sys.argv[1]+'/*.raw'));W,H,C=410,502,5;G=14;rows=-(-len(f)//C);w=C*(W+G)+G;h=rows*(H+G)+G;im=[bytearray(b'\x2a\x29\x26'*w) for _ in range(h)]
L=[bytes(((v>>11)*255//31,(v>>5&63)*255//63,(v&31)*255//31)) for v in range(65536)]
for n,p in enumerate(f):
    d=array.array('H',open(p,'rb').read());ox=G+n%C*(W+G);oy=G+n//C*(H+G)
    for y in range(H):
        t=max(0,84-y,y-417);k=0 if t==0 else int(84-(84*84-min(t,84)**2)**.5)
        im[oy+y][(ox+k)*3:(ox+W-k)*3]=b''.join(map(L.__getitem__,d[y*W+k:(y+1)*W-k]))
k=lambda t,b:struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
open(sys.argv[2],'wb').write(b'\x89PNG\r\n\x1a\n'+k(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+k(b'IDAT',zlib.compress(b''.join(b'\0'+bytes(r) for r in im),6))+k(b'IEND',b''))
