"""python tools/re/kh1skel.py <out.png>: skeletons and HD meshes of Sora, Riku and Kairi in rest pose (needs numpy, Pillow).
The .mdls joint and .cvbl mesh layouts are the ones OpenKH documents (Apache-2.0): OpenKh.Kh1 Mdls / Cvbl."""
import sys, struct, zlib, math
import kh1pkg, numpy as np
P=kh1pkg.Packages()
def asset(name):
    w=P.where(name); f=open(w[0],"rb"); f.seek(w[1]); seed=f.read(16)
    size,n,packed,_=struct.unpack("<iiii",seed); ents=[struct.unpack("<32siiii",f.read(0x30)) for _ in range(n)]
    def rd(ln,pk,al):
        L=pk if pk>=0 else ln
        if al: L=(L+15)&~15
        d=f.read(L)
        if pk>-2: d=kh1pkg._decrypt(d,seed)
        return zlib.decompress(d) if pk>-1 else d
    out={"":rd(size,packed,False)}
    f.seek((f.tell()-w[1]+15&~15)+w[1])
    for nm,off,orig,ln,pk in ents: out[nm.split(b"\0")[0].decode()]=rd(ln,pk,True)
    return out
def rot(x,y,z):
    c,s=math.cos,math.sin
    X=np.array([[1,0,0],[0,c(x),s(x)],[0,-s(x),c(x)]]);Y=np.array([[c(y),0,-s(y)],[0,1,0],[s(y),0,c(y)]]);Z=np.array([[c(z),s(z),0],[-s(z),c(z),0],[0,0,1]])
    return X@Y@Z
def joints(d):
    mo=struct.unpack_from("<i",d,0x80+8+24)[0]; b=0x80+mo
    jc,jo,_,mc=struct.unpack_from("<iiii",d,b); J=[]
    for i in range(jc):
        sx,sy,sz,idx,rx,ry,rz,_,tx,ty,tz,h=struct.unpack_from("<3fI3fi3fI",d,b+jo+48*i)
        m=np.eye(4); m[:3,:3]=np.diag([sx,sy,sz])@rot(rx,ry,rz); m[3,:3]=tx,ty,tz
        J.append([h&1023,m,None])
    for i in range(jc):
        m=J[i][1]; p=J[i][0]; k=0
        while p!=1023 and p<jc and k<99: m=m@J[p][1]; p=J[p][0]; k+=1
        J[i][2]=m
    return J
def mesh(d,J,faces=False,local=False):
    _,nm,nu,hu,_=struct.unpack_from("<IIHHI",d); o=16+(nu*32 if hu else 0); V=[]; st={}; T=[]
    for i in range(nm):
        u,js,mat,_,mo=struct.unpack_from("<HHiiI",d,o+16*i); st[js]=st.get(js,0)+1
        slot={}; q=mo+16
        while q<len(d):
            t,L=struct.unpack_from("<II",d,q)
            if t==1:
                n=struct.unpack_from("<I",d,q+8)[0]; v=q+32; sz={8:48,9:80,10:16}[js]
                for k in range(n):
                    a=v+k*sz
                    if js==8:
                        s=struct.unpack_from("<H",d,a+12)[0]; p=struct.unpack_from("<3f",d,a+32); prs=[(s,1.)]
                    elif js==9:
                        c=struct.unpack_from("<H",d,a+12)[0]; ss=d[a+24:a+32]; p=struct.unpack_from("<3f",d,a+32); w=struct.unpack_from("<8f",d,a+48); prs=list(zip(ss,w))[:c]
                    else:
                        p=struct.unpack_from("<3f",d,a); prs=[(struct.unpack_from("<H",d,a+12)[0],1.)]
                    q0=d[a+14:a+16]
                    if q0[1]==0 and q0[0] in (1,2): T.append([len(V)-2,len(V)-1,len(V)][::1 if q0[0]==1 else -1])
                    if local:
                        V.append([((np.array([*p,1.])@slot[s][2])[:3],slot[s][0],w) for s,w in prs]); continue
                    g=sum(np.array([*p,1.])@slot[s][1]*w for s,w in prs)
                    V.append((g[:3],[(slot[s][0],w) for s,w in prs]))
            elif t==17:
                j,s=struct.unpack_from("<II",d,q+8); M=J[j][2]; own=np.eye(4)
                if js==9: own=np.array(struct.unpack_from("<16f",d,q+16+112)).reshape(4,4); M=own@M
                slot[s]=(j,M,own)
            else: break
            q+=L
    return (V,st,T) if faces else (V,st)
if __name__=="__main__":
    from PIL import Image,ImageDraw
    im=Image.new("RGB",(1800,900),"white"); D=ImageDraw.Draw(im); R={}
    for c0,(n,f) in enumerate([("Sora","xa_ex_0010.mdls"),("Riku","xa_ex_1010.mdls"),("Kairi","xa_ex_1020.mdls")]):
        A=asset(f); J=joints(A[""]); print(n,len(J),{k:len(v) for k,v in A.items() if "cvbl" in k})
        c=[v for k,v in A.items() if "cvbl" in k][0]; V,st=mesh(c,J); X=np.array([v[0] for v in V]); lo,hi=X.min(0),X.max(0)
        print("  verts",len(V),"styles",st,"box",lo.round(1),hi.round(1))
        used=sorted({j for v in V for j,_ in v[1]}); print("  joints that hold skin:",len(used))
        k=min(560/(hi[0]-lo[0]),860/(hi[1]-lo[1])); m0=(lo+hi)/2
        f2=lambda p:(c0*600+300+(p[0]-m0[0])*k,450+(p[1]-m0[1])*k)
        for x in X: D.point(f2(x),fill="#999")
        for p,_,m in J:
            if p<len(J): D.line([f2(m[3]),f2(J[p][2][3])],fill="red")
        for i in used: D.text(f2(J[i][2][3]),str(i),fill="blue")
        R[n]=(J,used)
    im.save(sys.argv[1])
    for n in R:
        J,u=R[n]; print(n,"tree:"," ".join(f"{i}<{J[i][0]}({','.join(str(round(float(x))) for x in J[i][2][3,:3])})" for i in u))
