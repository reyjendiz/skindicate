# Pictures in the folders next to "_tool" -> tattoos in the game. Started by the .cmd file; the game must be closed.
import os,sys,re,glob,json,struct,hashlib,subprocess,time,io,contextlib,functools,multiprocessing
from concurrent.futures import ProcessPoolExecutor
FROZEN=getattr(sys,'frozen',False); HERE=os.path.dirname(os.path.dirname(sys.executable)) if FROZEN else os.path.dirname(os.path.abspath(__file__)) # frozen: _tool/add/add.exe
if not FROZEN: sys.path[:0]=[HERE,os.path.join(HERE,'stream-texture')]
import stream_texture
stream_texture.ttpf.read_pool_directory=functools.cache(stream_texture.ttpf.read_pool_directory) # a second each time, and the same for every picture
os.environ.setdefault("OPENBLAS_NUM_THREADS","1") # each picture has a process of its own
import numpy as np
from PIL import Image,ImageFilter,ImageDraw,ImageFont
from ink import ink
from soft import tone,blur
ROOT=os.path.dirname(HERE); GAME=os.path.dirname(ROOT)
NEXT=os.path.isdir(os.path.join(GAME,'plugins'))                # the public layout: <loader>/Skindicate next to <loader>/plugins
OUT=os.environ.get('TATTOO_OUT') or os.path.join(GAME,*(() if NEXT else ('VODKA Shared',)),'mods','textures','my-tattoos')
INPOOL=os.path.join('data','ttdb','peds','decorations_2_3.ttpf'); POOL=os.path.join(GAME,'Game',INPOOL)
VIEWS=['Спина','Перед','Ноги сзади','Ноги спереди','Руки']; SIDES=VIEWS+['Лицо']; LOOSE='Без места'; BODY='Всё тело'; WHO=('Люсия','Джейсон'); ASIS='Без места (как есть)'; KINDS=('.png','.webp','.jpg','.jpeg','.bmp'); LOOK=4; EN=bool(os.environ.get('TATTOO_EN')) or FROZEN and __import__('ctypes').windll.kernel32.GetUserDefaultUILanguage()&0x3ff not in (0x19,0x22) # EN
BODY_LOOK=6                                              # goes up when whole bodies are cut in a new way: those made before are made again
LIVE='live' in sys.argv[1:]                                     # started by the menu itself while the game may run: new ones are only added, nothing goes
SPARES=40                                                      # places for pictures that come while the game runs, 1.4 MB each
NEVER=set(open(os.path.join(HERE,'never.txt')).read().split()) if os.path.isfile(os.path.join(HERE,'never.txt')) else set() # SHA-1 of pictures that are never made into a tattoo
class Bad(Exception): pass
ENGLISH=os.path.isdir(os.path.join(ROOT,'Any place'))            # the folders' names on the disk; inside they keep the names above
NAMES={'Спина':'Back','Перед':'Front','Ноги сзади':'Legs back','Ноги спереди':'Legs front','Руки':'Arms','Без места':'Any place','Без места (как есть)':'Any place (as is)','Всё тело':'Whole body','Шаблоны':'Templates','Тело Люсия.png':'Body Lucia.png','Тело Джейсон.png':'Body Jason.png','Макет Люсия.png':'Sheet Lucia.png','Макет Джейсон.png':'Sheet Jason.png','Что получилось.png':'Result.png',' (чистый, для генератора).png':' (clean).png',' (с подписями).png':' (labels).png'}
nm=lambda n:NAMES[n] if ENGLISH else n
def find_game(): # the folder with the game's data: known, near, in the loader's log, or asked for
    global POOL
    note=os.path.join(HERE,'game.txt'); at=lambda d:os.path.isfile(os.path.join(d,INPOOL)); tries=[]
    try: tries.append(open(note,encoding='utf-8-sig').read().strip())
    except OSError: pass
    up=GAME
    for _ in range(3): tries+=[up,*glob.glob(os.path.join(glob.escape(up),'*',''))]; up=os.path.dirname(up)
    try: tries+=re.findall(r'game folder: (.+?)\s*$',open(os.path.join(GAME,'vise.log'),encoding='utf-8',errors='replace').read(),re.M)[-1:]
    except OSError: pass
    d=next((t for t in tries if t and at(t)),None)
    while not d and len(sys.argv)<2 and sys.stdin and sys.stdin.isatty():
        d=input('Where is the game? Drag its folder (with "data" inside) into this window and press Enter: ' if EN else 'Где игра? Перетащи сюда её папку (в ней есть «data») и нажми Enter: ').strip().strip('"')
        if not d: return
        if not at(d): d=next((x for x in glob.glob(os.path.join(glob.escape(d),'*','')) if at(x)),None)
    if d: POOL=os.path.join(d,INPOOL); open(note,'w',encoding='utf-8').write(os.path.normpath(d))
def align(im,T,big=None): # generators redraw the figure a little larger, smaller or aside: put it back over the template
    def body(q,n): return np.asarray(q.convert('RGB').resize((n,round(n*T.height/T.width)),Image.BOX)).min(2)<244
    def search(n,ks,x0,y0,span,step):
        t,m=body(T,n),body(im,n); h=len(t); best=(9,1,0,0)
        for k in ks:
            for dx in np.arange(x0-span,x0+span+1,step):
                X=np.rint((np.arange(n)+.5-n/2)*k+n/2+dx-.5).astype(int); mx=m[:,np.clip(X,0,n-1)]
                for dy in np.arange(y0-span,y0+span+1,step):
                    Y=np.rint((np.arange(h)+.5-h/2)*k+h/2+dy-.5).astype(int); e=(mx[np.clip(Y,0,h-1)]!=t).mean()
                    if e<best[0]: best=(e,k,dx,dy)
        return best
    if (body(T,128)!=body(im,128)).mean()>.6*body(T,128).mean(): return im if big is None else (im,big)   # no figure on it, only a drawing
    _,k,dx,dy=search(128,np.arange(.88,1.13,.03),0,0,10,2); e,k,dx,dy=search(512,k+np.arange(-.02,.021,.005),dx*4,dy*4,8,2); e,k,dx,dy=search(512,[k],dx,dy,2,1)
    W,H=T.size; s=W/512; ax=im.width/W; ay=im.height/H
    def move(q,z=1): return q.transform((W*z,H*z),Image.AFFINE,(k*ax,0,((1-k)*W/2+dx*s)*ax*z,0,k*ay,((1-k)*H/2+dy*s)*ay*z),Image.BICUBIC,fillcolor=(255,255,255,0))
    return move(im) if big is None else (move(im),move(big,big.width//im.width))
def on_template(path,view):
    # what was drawn, without the body under it: [(picture 1024x1024, rectangle in canvas widths)]; the arms' four panels are a picture each: each lies on the skin its own way
    T=Image.open(os.path.join(ROOT,nm('Шаблоны'),nm(view)+nm(' (чистый, для генератора).png'))).convert('RGB'); W,H=T.size
    im=Image.open(path).convert('RGBA')
    flat=np.asarray(im)[...,3].min()>250
    if flat: im=align(im,T)
    if abs(im.width/im.height/(W/H)-1)>.05: raise Bad(f'{im.width}x{im.height} is not the shape of the template {W}x{H}. Keep the shape of the template or put the picture in the folder "{LOOSE}"' if EN else f'размер {im.width}x{im.height} не похож на шаблон {W}x{H}. Картинка должна быть того же вида, что и шаблон, или клади её в папку «{LOOSE}»')
    a=np.asarray(im.resize((W,H),Image.LANCZOS),float); op=a[...,3]/255; c=a[...,:3]
    if flat: # a flat picture: the background under the drawing is a template or white paper, whichever is nearer
        own=os.path.join(ROOT,nm('Шаблоны'),nm(view)+nm(' (с подписями).png')); backs=[Image.new('RGB',(W,H),'white'),T]+([Image.open(own).convert('RGB')] if os.path.isfile(own) else [])
        near=min(backs,key=lambda b:np.median(np.abs(np.asarray(b,float)-c),axis=None)+np.abs(np.asarray(b,float)-c).mean())
        b=np.asarray(near.filter(ImageFilter.MinFilter(13)),float); hi=np.asarray(near.filter(ImageFilter.MaxFilter(13)),float)
        d=np.maximum(b-c,c-hi).clip(0).max(2); op=((d-24)/70).clip(0,1)*(np.asarray(im.resize((W,H)).getchannel('A').filter(ImageFilter.MinFilter(7)))>250)
    far=T.resize((W//8,H//8),Image.BOX).convert('L').point(lambda v:255*(v<246)).filter(ImageFilter.MaxFilter(9)).resize((W,H)); op=op*(np.asarray(far)>127) # far from the body nothing can show
    ink_=np.asarray(Image.fromarray(((op>.2)*255).astype('uint8')).filter(ImageFilter.BoxBlur(12)))>14 # specks do not count
    ink_&=op>.1
    if ink_.mean()<.0002: raise Bad('nothing is drawn on it' if EN else 'на картинке ничего не нарисовано')
    grey=(np.ptp(c,axis=2)[op>.4]>40).mean()<.03 if (op>.4).any() else True
    if view!='Руки': return [cut_out(op,c,ink_,grey,flat)]
    out=[]
    for i in range(4):
        on=np.zeros(W,bool); on[W*i//4:W*(i+1)//4]=True
        if (ink_&on).mean()>=.0002: out.append(cut_out(op*on,c,ink_&on,grey,flat))
    if not out: raise Bad('nothing is drawn on it' if EN else 'на картинке ничего не нарисовано')
    return out
def drawn_on(im): # where a sheet, made small, is not bare paper
    n=768; q=im.convert('RGB').resize((n,max(1,round(n*im.height/im.width))),Image.BOX); a=np.asarray(q,float); h=len(a)
    rim=np.concatenate([a[:3].reshape(-1,3),a[-3:].reshape(-1,3),a[:,:3].reshape(-1,3),a[:,-3:].reshape(-1,3)]); return np.abs(a-np.median(rim,0)).max(2)>12
def figures(im): # the two figures of a sheet, front and back, whatever is round them: their rectangles, or nothing
    on=drawn_on(im); h,n=on.shape; out=[]
    for x0,x1 in ((0,n//2),(n//2,n)): # the largest piece in each half
        m=on[:,x0:x1]; lab=pieces(m); k=np.bincount(lab[m]) if m.any() else [0]
        if max(k)<.02*m.size: return None
        y,x=np.nonzero(lab==np.argmax(k)); out.append(((x.min()+x0)/n,y.min()/h,(x.max()+1+x0)/n,(y.max()+1)/h))
    size=[((b[2]-b[0])*im.width,(b[3]-b[1])*im.height) for b in out]
    return out if all(.55<w/k<.85 and b[3]-b[1]>.45 for (w,k),b in zip(size,out)) and .8<size[0][1]/size[1][1]<1.25 else None
def panels(im): # the six shapes of a "Макет ….png": front, back, two arms, face, back of the head: their rectangles, or nothing
    on=drawn_on(im); h,n=on.shape; lab=pieces(on); k=np.bincount(lab[on]) if on.any() else []; out=[]
    for i in np.argsort(k)[::-1][:6]:
        if k[i]<.008*on.size: return None
        y,x=np.nonzero(lab==i); out.append((x.min()/n,y.min()/h,(x.max()+1)/n,(y.max()+1)/h))
    tall=sorted(b for b in out if b[3]-b[1]>.7); rest=sorted((b for b in out if b not in tall),key=lambda b:b[1]+b[3])
    return tall+sorted(rest[:2])+sorted(rest[2:]) if len(tall)==2 and len(rest)==4 and max(b[2] for b in tall)<min(b[0]+b[2] for b in rest)/2 else None
def home(im,big,at_,who): # each shape back to its place on the sheet
    T=Image.open(os.path.join(ROOT,nm('Шаблоны'),nm(f'Макет {who}.png'))).convert('RGB'); W,H=T.size; f=big.width/im.width; z=2 if f>1 else 1; q,g=Image.new('RGB',(W,H),'white'),Image.new('RGB',(W*z,H*z),'white'); off=[]; to=panels(T); solid=lambda v:np.asarray(v).min(2)<244; m,mt=solid(im),solid(T)
    for b,t in zip(at_,to):
        b=np.array([b[0]*im.width,b[1]*im.height,b[2]*im.width,b[3]*im.height]); t=np.array([t[0]*W,t[1]*H,t[2]*W,t[3]*H]); way=lambda b:(b[2:]-b[:2])/(t[2:]-t[:2])
        if not .85<np.divide(*way(b))<1.18: return None
        x0,y0=np.maximum(t[:2]-20,0).astype(int); x1,y1=np.minimum(t[2:]+20,(W,H)).astype(int); x,y=np.arange(x0,x1,4)+.5,np.arange(y0,y1,4)+.5; one=mt[y.astype(int)][:,x.astype(int)]
        def err(b): k=way(b); return (m[((y-t[1])*k[1]+b[1]).astype(int).clip(0,im.height-1)][:,((x-t[0])*k[0]+b[0]).astype(int).clip(0,im.width-1)]!=one).sum()/one.sum()
        e=err(b)
        for d in (.008,.004,.002,.001,.0005): # its four sides, one at a time, for as long as it fits better
            better=True
            while better:
                better=False
                for c in (b+d*im.width*np.array(v) for v in ((1,0,0,0),(-1,0,0,0),(0,1,0,0),(0,-1,0,0),(0,0,1,0),(0,0,-1,0),(0,0,0,1),(0,0,0,-1),(1,0,1,0),(-1,0,-1,0),(0,1,0,1),(0,-1,0,-1))):
                    if (n:=err(c))<e: b,e,better=c,n,True
        k=way(b)
        for i,n,r,to_ in ((im,1,1,q),(big,f,z,g)): to_.paste(i.transform(((x1-x0)*r,(y1-y0)*r),Image.AFFINE,(k[0]*n/r,0,(b[0]-(t[0]-x0)*k[0])*n,0,k[1]*n/r,(b[1]-(t[1]-y0)*k[1])*n),Image.BICUBIC,fillcolor='white'),(x0*r,y0*r))
        off.append(e)
    return max(off),who,T,[(q,g)],np.mean(off)+2*np.abs(np.array(at_)-to).mean() # the last: whose sheet it is
def pieces(m): # numbers of the connected pieces
    lab=np.where(m,np.arange(1,m.size+1).reshape(m.shape),0)
    while True:
        was=lab
        for ax in (0,1):
            for way in (1,-1): # the largest number runs along each unbroken row, then column
                l=np.moveaxis(lab,ax,0)[::way]; g=np.moveaxis(m,ax,0)[::way]; o=l.copy()
                for i in range(1,len(o)): o[i]=np.where(g[i],np.maximum(o[i],np.where(g[i-1],o[i-1],0)),0)
                lab=np.moveaxis(o[::way],0,ax)
        if (lab==was).all(): return lab
def head_home(q,big,one): # the head is often drawn wider than on the template and aside: row by row its outline is put back onto the template's, or that would lie across the drawing
    a=np.asarray(q,float); H,W=a.shape[:2]; m,t=((np.asarray(v).min(2)<244) for v in (q,one)); top=[int((v.sum(1)>20).argmax()) for v in (m,t)]; ends=lambda v:(v.argmax(1),W-1-v[:,::-1].argmax(1)); (l0,r0),(l,r)=ends(m),ends(t)
    wide=(r-l)[:H//2]; ear=top[1]+int(wide[top[1]:top[1]+220].argmax()); neck=ear+int(wide[ear:ear+140].argmin()); y=np.arange(neck+40); n=np.arange(H); on=y.clip(top[1]+4); up=lambda v:v+(top[0]-top[1])*((ear-v)/(ear-top[1])).clip(0,1)
    calm=lambda v:even(np.median(np.lib.stride_tricks.sliding_window_view(np.pad(v,8,'edge'),17),1),8)*((neck+40-y)/40).clip(0,1); dl,dr=(calm((np.interp(up(on),n,f)-g[on]).clip(-60,60)) for f,g in ((l0,l),(r0,r)))
    if max(np.abs(dl).max(),np.abs(dr).max())<6: return q,big
    x=np.arange(W)[None]; k=((x-l[on][:,None])/(r-l)[on][:,None]).clip(0,1); x=x+dl[:,None]+(dr-dl)[:,None]*k; v=np.broadcast_to(up(y)[:,None],x.shape)
    def move(q):
        z=q.width//W; X,Y=(((np.asarray(Image.fromarray(m.astype('float32')).resize((W*z,len(y)*z),Image.BILINEAR))+.5)*z-.5).clip(0,n*z-1.01) for m,n in ((x,W),(v,H))); i,j=Y.astype(int),X.astype(int); f,g=(Y-i)[...,None],(X-j)[...,None]
        a=np.array(q,'float32'); a[:len(X)]=(a[i,j]*(1-g)+a[i,j+1]*g)*(1-f)+(a[i+1,j]*(1-g)+a[i+1,j+1]*g)*f; return Image.fromarray(a.round().astype('uint8'))
    return move(q),move(big)
CHIN={'Люсия':324,'Джейсон':334}                          # where the face ends on the template
def no_chin(op,y): # the template has no line under the face, but generators draw one: a thin even curve along the chin, bare skin over it and not a whole drawing hanging on it, is taken out
    x=np.arange(708,829); u=x-768.; mid=(y-.0097*u**2).round().astype(int); j=np.arange(-26,27); e=1-np.stack([op[mid+d,x] for d in j],1); m=np.abs(u)<=40
    d=j[path(e+np.abs(j)*.004,.05)]; f=np.polyval(np.polyfit(u[m],d[m],1),u); at=lambda v:np.stack([op[(mid+f+i).round().astype(int),x] for i in v]); dark=at(range(-5,6)).max(0)>.45
    if (np.abs(d-f)[m]<=4).mean()<.85 or dark[m].mean()<.9 or (at(range(-16,-9)).max(0)[m]<.3).mean()<.6 or at(range(10,24))[:,m].mean()>.42: return op
    op=op.copy(); rest=np.minimum(at((-12,-11,-10)).min(0),at((10,11,12)).min(0))
    for i in range(-9,10): r=(mid+f+i).round().astype(int); op[r,x]=np.minimum(op[r,x],rest)
    return op
RIM=10                                                   # dots of the outline round the figure
def peel(m,n): # n dots off a shape all round; by turns square and cross, so slanting edges lose as much as straight ones
    for i in range(n): v=m.copy(); v[1:]&=m[:-1]; v[:-1]&=m[1:]; h=m if i%2 else v.copy(); v[:,1:]&=h[:,:-1]; v[:,:-1]&=h[:,1:]; m=v
    return m
def on_body(path_,big=None): # one drawing over the whole body, on "Тело ….png": cut into the pictures of a set. Where things lie is told by the picture itself, the lines are taken from the enlarged one
    def sheet_(p): im=Image.open(p).convert('RGBA'); white=Image.new('RGBA',im.size,'white'); white.alpha_composite(im); return white.convert('RGB')
    im=sheet_(path_); at_=figures(im); best=None; P=(1536,2048); Z=2 if big else 1; big=sheet_(big) if big else im # Z: how much finer the enlarged one is worked with
    a=np.asarray(im,float); rim=np.median(np.concatenate([a[:4].reshape(-1,3),a[-4:].reshape(-1,3),a[:,:4].reshape(-1,3),a[:,-4:].reshape(-1,3)]),0) # its paper made white: a generator tints it
    if rim.min()>170: im,big=(Image.fromarray((np.asarray(v,float)*(255/rim)+(rim.min()<254)*4).clip(0,255).astype('uint8')) for v in (im,big))
    six=None if at_ else panels(im)
    if not at_ and not six: raise Bad('all the shapes of the template "Sheet ….png" are needed, apart from each other' if EN else 'нужны все части макета «Макет ….png», отдельно друг от друга')
    if six: best=min((h for w in WHO if (h:=home(im,big,six,w))),key=lambda h:h[4],default=None); best=best and best[:4]
    for who in WHO if at_ else ():
        T=Image.open(os.path.join(ROOT,nm('Шаблоны'),nm(f'Тело {who}.png'))).convert('RGB'); half=[]; off=[]
        for i,(b,t) in enumerate(zip(at_,figures(T))):
            t=(t[0]*T.width-i*P[0],t[1]*P[1],t[2]*T.width-i*P[0],t[3]*P[1]); b=(b[0]*im.width,b[1]*im.height,b[2]*im.width,b[3]*im.height); kx,ky=(b[2]-b[0])/(t[2]-t[0]),(b[3]-b[1])/(t[3]-t[1])
            if not .85<kx/ky<1.18: break
            f=big.width/im.width; q,g=(v.transform((P[0]*z,P[1]*z),Image.AFFINE,(kx*n/z,0,(b[0]-t[0]*kx)*n,0,ky*n/z,(b[1]-t[1]*ky)*n),Image.BICUBIC,fillcolor='white').convert('RGBA') for v,n,z in ((im,1,1),(big,f,Z))); one=T.crop((i*P[0],0,(i+1)*P[0],P[1])); on_white=lambda v:(w:=Image.new('RGBA',v.size,'white'),w.alpha_composite(v))[0].convert('RGB'); q,g=head_home(*map(on_white,align(q,one,g)),one)
            solid=lambda v:np.asarray(v.resize((384,512),Image.BOX)).min(2)<244
            half.append((q,g)); off.append((solid(q)!=solid(one)).sum()/solid(one).sum())
        if len(half)==2 and (not best or max(off)<best[0]): best=max(off),who,T,half
    if not best or best[0]>.22: raise Bad('the figures have changed too much, ask to keep them as on the template' if EN else 'фигуры слишком изменились, попроси оставить их как на разметке')
    _,who,T,half=best; c,fine=(np.concatenate([np.asarray(h,'float32') for h in v],1) for v in zip(*half)); H,W=c.shape[:2]
    b=np.asarray(T,float); plain=np.abs(b-(236,225,216)).max(2)<3; tint=lambda c:np.median((c-b)[plain&(c.min(2)>150)],0).clip(-40,40) if (plain&(c.min(2)>150)).sum()>5000 else 0 # the skin's colour, as the generator made it
    shape=lambda v:peel(~peel(~((v.min(2)<244)|peel(b.min(2)<244,24)),5),5); own=shape(c); known=peel(own,RIM); rest=peel(shape(b),RIM)&(((236,225,216)-b).max(2)>24)&(bool(six)|(np.abs(np.arange(W)%P[0]-P[0]//2)<60)) # the outline as it was drawn anew is no tattoo either; it is as thick on every sheet. rest: what the empty template itself would leave, a ring between Jason's legs
    y,x=np.nonzero(~peel(~known,14 if six else 7)&~known); g=np.asarray(Image.fromarray((own*255).astype('uint8')).resize((W//2,H//2),Image.BOX).filter(ImageFilter.GaussianBlur(6)),float); gy,gx=(v[(y//2).clip(0,H//2-1),(x//2).clip(0,W//2-1)] for v in np.gradient(g)); l=np.maximum(np.hypot(gy,gx),1e-6); fy,fx=y.copy(),x.copy(); go=np.arange(len(y))
    for i in range(1,24 if six else 16): # a line that reaches the outline goes on under it: each dot there is as the nearest one inwards
        Y,X=(y[go]+gy[go]/l[go]*i).round().astype(int).clip(0,H-1),(x[go]+gx[go]/l[go]*i).round().astype(int).clip(0,W-1); on=known[Y,X]; fy[go[on]],fx[go[on]]=Y[on],X[on]; go=go[~on]
    def over(A): # on a finer picture a dot is Z by Z
        A=A.copy(); z=len(A)//H
        for i in range(z*z): A[y*z+i//z,x*z+i%z]=A[fy*z+i//z,fx*z+i%z]
        return A
    pale=(((236,225,216)-b).clip(0,20)*2*known[...,None]*bool(six)).astype('float32') # the face is shaded a little on the sheet, and a generator makes that stronger
    finer=lambda m:m if Z==1 else m.repeat(Z,0).repeat(Z,1)
    def drawn(c,grey=None):
        z=len(c)//H; s=(np.array((236,225,216))+tint(c[::z,::z])).astype('float32'); on=known if z==1 else finer(known); dark=(s-c-pale.repeat(z,0).repeat(z,1)).max(2)*on; light=(c-s).max(2)*on; op=((np.maximum(dark,light)-24)/70).clip(0,1)
        if grey is None: grey=(np.ptp(c,axis=2)[op>.4]>45).mean()<.03 if (op>.4).any() else True
        return ((dark-16)/165).clip(0,1)**.85 if grey else op,grey # white in a black and white drawing is bare skin; its shades stay shades
    op,grey=drawn(c); bare=(op if six else no_chin(op,CHIN[who])).copy()
    for h in (slice(0,W),) if six else (slice(0,P[0]),slice(P[0],W)): # the ring goes only where bare skin is round it: in a drawing that covers the place it would leave a hole
        ring=~peel(~rest[:,h],9); near=~peel(~rest[:,h],24)&~ring&known[:,h]
        if ring.any() and (op[:,h][near]>.3).mean()<.4: bare[:,h][ring]=0
    gone=bare<op; c=over(fine); op=drawn(fine,grey)[0]; op=over(np.where(finer(gone),np.minimum(op,finer(bare)),op).astype('float32'))
    q=np.asarray(Image.fromarray((op*255).astype('uint8')).resize((768,512),Image.BOX).filter(ImageFilter.MaxFilter(7)))>50; lab=pieces(q); k=np.bincount(lab.ravel())[lab] # specks with nothing round them: rests of the outline
    op=op*finer(np.asarray(Image.fromarray(((q&(k<130))*255).astype('uint8')).resize((W,H)))<128)
    M=np.load(os.path.join(HERE,'body_map.npz')); field=lambda n,by:np.cumsum(M[f'{who}_{n}_n' if six and f'{who}_{n}_n' in M else f'{who}_{n}'],1,'uint16').astype('float32')/by; out=[]
    def spot(A,x,y): # the drawing at places of the sheet
        h,w=A.shape; x=x*(w/W)-.5; y=y*(h/H)-.5; x,y=x.clip(0,w-1.01),y.clip(0,h-1.01); x0,y0=x.astype(int),y.astype(int); fx,fy=x-x0,y-y0
        return A[y0,x0]*(1-fx)*(1-fy)+A[y0,x0+1]*fx*(1-fy)+A[y0+1,x0]*(1-fx)*fy+A[y0+1,x0+1]*fx*fy
    def take(A,x,y,back): # ... of one figure of the sheet with two; the back's is a mirror image. On the other sheet the head is apart
        if not six: return spot(A,W-x if back else x,y)
        X=(x-768)/s0*(-1 if back else 1); Y=mid0-(y-1024)/s0; h=((Y-chin+.011)/.006+.5).clip(0,1)
        return spot(A,M['new_mid'][0,back]+X*s1,y1-(Y-my)*s1)*(1-h)+spot(A,M['new_mid'][1,back]+X*hs,yh-(Y-hy)*hs)*h
    have=M[f'{who}_have']
    if six:
        s0,mid0,s1,my,y1,hs,hy,yh,chin,cut_=M[f'{who}_new']; Yv,half_,*mids=M[f'{who}_arm']; V=np.linspace(0,1,len(Yv)); q=field('strip',16); on=known.astype('float32'); have=have&(np.minimum(take(on,q[...,0],q[...,1],0),take(on,q[...,2],q[...,3],1)).mean(1)>.3)
        @functools.cache
        def round_(i): # the long edges of an arm meet on its inner side: how far apart their lines are, all along, and how wide the bare strips at the edges
            q=np.asarray(Image.fromarray((known*(op if Z==1 else op.reshape(H,Z,W,Z).mean((1,3)))*255).astype('uint8')).filter(ImageFilter.GaussianBlur(3)),float)/255; y=np.arange(Yv[0],Yv[-1]); w=np.interp(y,Yv,half_)[:,None]; c=M['new_mid'][1,i]; n=np.arange(12,30,3)[None]; D=np.arange(-24,25,2.)
            e=np.stack([np.abs(spot(q,c-w+n,y[:,None]+d/2)-spot(q,c+w-n,y[:,None]-d/2)).mean(1)*(y>Yv[0])*(y<np.interp(.735,V,Yv)-12)*(y>np.interp(cut_,V,Yv)+12) for d in D],1); e=np.stack([even(e[:,j],3) for j in range(len(D))],1)+.0015*np.abs(D)
            off=np.arange(0,70,3.)[None]; L,R=(spot(q,c+k*(w-off),y[:,None])>.15 for k in (-1,1)); return y,even(D[path(e,.06)],6),*both_in(*(first(v,3,(y>np.interp(cut_,V,Yv))&(y<np.interp(.735,V,Yv)))for v in (L,R))),top(q,c)
        def top(q,c): # how far below its upper edge the drawing of an arm begins, if it is one that fills the width: then it is drawn up to the shoulder's, over the bare strip of both
            x=np.linspace(-.8,.8,90)[:,None]; off=np.arange(0,90,3.)[None]; y=np.interp(cut_,V,Yv)+off; a=first(spot(q,c+x*np.interp(y,Yv,half_),y+0*x)>.15,3); return float(np.nanmedian(a)) if (~np.isnan(a)).mean()>.7 and np.nanmedian(a)>=9 else 0
        def sleeve(k,N): # where the dots of an arm's picture lie on its unrolled sheet, and how much of them does
            m=M[f'{who}_put'][k-4]; a=(np.arange(N)+.5)/N; a,b=np.meshgrid(a-m[4],a-m[5]); det=m[0]*m[3]-m[1]*m[2]; u,v=(a*m[3]-b*m[2])/det,(b*m[0]-a*m[1])/det; i=(k-4)//2
            d=(u-np.interp(v,V,mids[i])+.5)%1-.5; y=np.interp(v,V,Yv); t,mv,gl,gr,up=round_(i); ys=np.interp(cut_,V,Yv); lo=cut_-.03*(up>0); y=np.where((v<cut_+.08)&(up>0),ys+up+((v-lo)/(.08+cut_-lo)).clip(0,1)*(np.interp(cut_+.08,V,Yv)-ys-up),y); d=d*M[f'{who}_flip'][i]; near=((np.abs(d)-.25)/.25).clip(0,1)
            y=np.where(v>.88,0,y) # the fingers: bare, the heads lie below the arms
            return M['new_mid'][1,i]+d*2*np.interp(v,V,half_)+near*np.where(d<0,np.interp(y,t,gl),-np.interp(y,t,gr)),y-np.interp(y,t,mv)/2*np.sign(d)*near,((v-lo)/.008+.5).clip(0,1)
    strip=field('strip',16); pull=None
    if six: # generators leave a bare strip along the outline: on the body's sides front and back are drawn out to each other, so that one whole tattoo comes of them
        q=np.asarray(Image.fromarray(((op if Z==1 else op.reshape(H,Z,W,Z).mean((1,3)))*255).astype('uint8')).filter(ImageFilter.GaussianBlur(2)),float)/255; off=np.arange(0,46,2.)[None]; pull=[]; body=have&(strip[:,strip.shape[1]//2,1]>1024-(chin-.03-mid0)*s0)
        for k,(a,b) in enumerate(((0,-1),(-1,0))):
            n=strip[:,b,2*k:2*k+2]-strip[:,a,2*k:2*k+2]; n=np.stack([even(n[:,j],4) for j in (0,1)],1); n/=np.linalg.norm(n,axis=1)[:,None]+1e-6; p=strip[:,strip.shape[1]//2,2*k:2*k+2]
            pull.append((n,first(take(q,p[:,:1]+n[:,:1]*off,p[:,1:]+n[:,1:]*off,k)>.15,2,body)))
        g=both_in(*(np.where(body,d,np.nan) for _,d in pull)); pull=[n*d[:,None] for (n,_),d in zip(pull,g)]; strip=strip+np.concatenate(pull,1)[:,None]
    past=float(M['past']); along=M[f'{who}_along']/127*float(M['row']); cut,move=seam(op if Z==1 else op.reshape(H,Z,W,Z).mean((1,3)),strip,have,along,take); n=np.arange(len(cut))
    for k in range(sum(f'{who}_{k}_rect' in M for k in range(10))): # the last is the head, all the way round
        N=2048 if Z>1 and (six or int(M[f'{who}_{k}_rect'][0])<4) else 1024 # the trunk and the legs are large: there the game has such pictures too
        def big(A): # between the map's points, except where it jumps
            f=Image.fromarray(A); a,n=(np.asarray(f.resize((N,N),m)) for m in (Image.BILINEAR,Image.NEAREST)); return np.where(np.abs(a-n)>(np.ptp(A)*.013),n,a)
        xy=field(f'{k}_xy',16); f0,f1,b0,b1=(big(xy[...,j]) for j in range(4)); c_=big(field(f'{k}_side',30000)-1); row=big(field(f'{k}_row',8)); wt=np.asarray(Image.fromarray(M[f'{who}_{k}_w']).resize((N,N),Image.BILINEAR),float)/255
        on=lambda v:np.interp(row,n,v); d=on(move)*np.asarray(Image.fromarray(M[f'{who}_{k}_go']).resize((N,N),Image.BILINEAR),float)/255; dx,dy=d*on(along[:,0]),d*on(along[:,1]); f0,f1,b0,b1=f0+dx,f1+dy,b0-dx,b1-dy
        if pull: go_=np.asarray(Image.fromarray(M[f'{who}_{k}_go']).resize((N,N),Image.BILINEAR),float)/255; f0,f1,b0,b1=(x+go_*on(p[:,j]) for x,p,j in ((f0,pull[0],0),(f1,pull[0],1),(b0,pull[1],0),(b1,pull[1],1)))
        t=((c_/past-on(cut))/.16+.5).clip(0,1); t=np.where(c_>=past,1,np.where(c_<=-past,0,t)); both=lambda A:take(A,f0,f1,0)*t+take(A,b0,b1,1)*(1-t)
        if six and int(M[f'{who}_{k}_rect'][0])==4: X_,Y_,g_=sleeve(k,N); flat_=both; both=lambda A:flat_(A)*(1-g_)+spot(A,X_,Y_)*g_
        A=both(op); q=np.asarray(colours(A,None if grey else [both(c[...,i]*op) for i in range(3)],grey,lambda a:shades(a,N//1024))).copy(); a=q[...,3]/255; q[...,3]=((1-(1-a)**wt)*255).round() # two pictures over each other make the whole again
        if (q[...,3]>70).mean()<.0004: continue
        out.append((Image.fromarray(q),tuple(map(float,M[f'{who}_{k}_rect'][1:])),SIDES[int(M[f'{who}_{k}_rect'][0])]))
    if not out: raise Bad('nothing is drawn on it' if EN else 'на картинке ничего не нарисовано')
    return out
FILLED=.6 # the share of an edge that has ink near it
def first(on,step,live=slice(None),r=30): # how wide the bare strip at the edge is, all along: the nearest ink of the r rows round each; nan: no ink near. Only in a drawing that fills the edge: single lines stay as they are drawn
    if on[live].any(1).mean()<FILLED: return np.full(len(on),np.nan)
    a=np.where(on.any(1),on.argmax(1)*step,np.inf); a=np.lib.stride_tricks.sliding_window_view(np.pad(a,r,constant_values=np.inf),2*r+1).min(1); return np.where(np.isinf(a),np.nan,a)
def both_in(a,b): k=np.isnan(a)|np.isnan(b); return even(np.where(k,0,a),6),even(np.where(k,0,b),6) # only where both sides have a drawing: a bare side stays bare
def path(e,turn): # the cheapest way through the rows of e, at most one place aside from row to row
    n,m=e.shape; go=np.empty((n,m),int); s=e[0]
    for i in range(1,n):
        three=np.stack([np.r_[9e9,s[:-1]]+turn,s,np.r_[s[1:],9e9]+turn]); j=three.argmin(0); go[i]=np.arange(m)+j-1; s=three.min(0)+e[i]
    way=np.empty(n,int); way[-1]=s.argmin()
    for i in range(n-1,0,-1): way[i-1]=go[i,way[i]]
    return way
def even(v,r): return np.convolve(np.pad(v,r,'edge'),np.ones(2*r+1)/(2*r+1),'valid')
def seam(op,strip,have,along,take): # along the outline of the figure, where front and back both have a drawing: how far to move them along it so that their lines meet, and then the line on which they differ least
    q=np.asarray(Image.fromarray((op*255).astype('uint8')).filter(ImageFilter.GaussianBlur(3)),float)/255; n,m,_=strip.shape
    F=lambda d:take(q,strip[...,0]+d*along[:,:1],strip[...,1]+d*along[:,1:],0); B=lambda d:take(q,strip[...,2]-d*along[:,:1],strip[...,3]-d*along[:,1:],1); mid=slice(m//4,m-m//4)
    D=np.arange(-9,9.01,.5); e=np.stack([np.abs(F(d)-B(d))[:,mid].mean(1)*have for d in D],1); e=np.stack([even(e[:,j],2) for j in range(len(D))],1)+.004*np.abs(D)
    move=even(D[path(e,.12)],4); d=move[:,None]
    e=np.abs(F(d)-B(d))*have[:,None]+.03*np.abs(np.linspace(-1,1,m)); e[:,:2]=e[:,-2:]=9
    return even(path(e,.02)/(m-1)*2-1,5),move
def shades(a,z=1): # of a drawing with shades of its own, over the whole body: they stay as they are, only a little spread under the skin
    return np.maximum(a*.85,.2*blur(a,4*z))
def colours(A,c,grey,ton=None): # c: the colours times how solid they are
    if grey and ton: o=np.empty((*A.shape,4),'uint8'); o[...,:3]=(34,46,58); o[...,3]=(ton(A)*255).round(); return Image.fromarray(o)
    if grey: return tone(A)
    o=np.empty((*A.shape,4),'uint8'); o[...,3]=A*.88*255
    for k in range(3): o[...,k]=(c[k]/np.maximum(A,.02)).clip(0,255)
    return Image.fromarray(o)
def cut_out(op,c,ink_,grey,flat):
    H,W=op.shape; y,x=np.flatnonzero(ink_.any(1)),np.flatnonzero(ink_.any(0)); x0,x1,y0,y1=x[0],x[-1]+1,y[0],y[-1]+1
    s=max(x1-x0,y1-y0); w=max(x1-x0,s*.25)*1.08; h=max(y1-y0,s*.25)*1.08; cx,cy=(x0+x1)/2,(y0+y1)/2 # room for a clear edge
    box=(cx-w/2,cy-h/2,cx+w/2,cy+h/2); cut=lambda A:np.asarray(Image.fromarray(A.astype('float32')).transform((1024,1024),Image.EXTENT,box,Image.BICUBIC,fillcolor=0)).clip(0,None)
    A=cut(op).clip(0,1)
    if grey and not flat: A=A*(1-cut(c.mean(2)*op)/255/np.maximum(A,.05)).clip(.0,1)
    return colours(A,None if grey else [cut(c[...,k]*op) for k in range(3)],grey),(cx/W,cy/W,w/W,h/W)
def as_body(path,big): # a full body sheet that went into the folder for loose drawings is told by its two figures
    try: return on_body(path,big)
    except Bad: return None
def wanted(path,view): # the longest side a picture needs for sharp lines, if it is smaller than that
    if view not in (BODY,LOOSE): return
    try: im=Image.open(path); im.load()
    except Exception: return
    side=6144 if im.width>im.height and (figures(im) or panels(im)) else 1024
    return max(im.size)<side*.9 and side
def enlarge(todo): # {tattoo: enlarged picture, or '' if it should be made larger another time}. upscale.py is not there on every computer: then everything stays as it is
    tool=os.path.join(HERE,'upscale.py')
    if not todo or not os.path.isfile(tool): return {}
    own=open(tool,encoding='utf-8').readline()[2:].strip(); small={k:s for k,j in todo.items() if (s:=wanted(j[0],j[1]))}; d=os.path.join(HERE,'big'); at=lambda k:os.path.join(d,k+'.png')
    if not os.path.isfile(own): return {}
    if small and not LIVE: # the running game needs the graphics card for itself
        os.makedirs(d,exist_ok=True); new=[k for k in small if not os.path.isfile(at(k)) or max(Image.open(at(k)).size)<small[k]*.6]; note=os.path.join(d,'list.txt')
        if new:
            print('Making small pictures larger:' if EN else 'Увеличиваю мелкие картинки:',len(new),flush=True); open(note,'w',encoding='utf-8').write(''.join(f'{todo[k][0]}\t{at(k)}\t{max(small[k],2048)}\n' for k in new))
            try: subprocess.run([own,'-X','utf8',tool,'list',note],stdin=subprocess.DEVNULL,capture_output=True,timeout=60+20*len(new),creationflags=subprocess.CREATE_NO_WINDOW)
            except (OSError,subprocess.TimeoutExpired) as e: print('They stay as they are:' if EN else 'Остались как есть:',e)
    return {k:'' if LIVE else at(k) if os.path.isfile(at(k)) else None for k in small} # in the running game a new picture takes the place of a spare one, and those have the usual size
def begin(pool):
    global POOL; POOL=pool
def store(q,name): # the picture as a texture of the game; its key
    png,out=os.path.join(OUT,name+'.png'),os.path.join(OUT,name+'.dgtex'); q.save(png); said=io.StringIO()
    try:
        with contextlib.redirect_stdout(said): bad=stream_texture.main(['add','--pool',POOL,'--png',png,'--out',out,'--name',name,'--template','C54ED6CA2E49A756' if q.width==1024 else '07305E458AF84356'])
    except SystemExit as e: bad=e
    m=re.search(r'key 0x([0-9A-F]{16})',said.getvalue())
    if bad or not m or int(m[1],16)&3!=2: raise Bad(('the game file could not be made: ' if EN else 'игровой файл не собрался: ')+str(bad or said.getvalue())[-300:])
    return m[1]
def grey_copy(name): # of a coloured picture, for the menu's black and white; '' if it has no colours. The menu's figure shows the same way
    try:
        a=np.asarray(Image.open(os.path.join(OUT,name+'.png')).convert('RGBA'),'float32'); on=a[...,3]>60
        if not on.any() or (np.ptp(a[...,:3],axis=2)[on]>40).mean()<.03: return ''
        o=np.empty(a.shape,'uint8'); o[...,:3]=(34,46,58); o[...,3]=(a[...,3]*np.sqrt(1-a[...,:3].mean(2)/255)).round(); return store(Image.fromarray(o),name+'g')
    except Exception as e: print('No black and white copy:' if EN else 'Не вышла ч/б копия:',name,e); return ''
def convert(job):
    path,view,name,job_name,big,*old=job; made=[]; old={(t['view'],*('%.4f'%q for q in t['rect'])):t['file'] for t in (old[0] if old else [])} # cut anew each piece keeps its name, and with it the key by which it is worn
    try:
        if view==ASIS:
            q=Image.open(path).convert('RGBA'); q=q if q.size==(1024,1024) else ink(path); parts=[(q,(.5,.5,.35,.35))]
        elif view==BODY: parts=on_body(path,big)
        elif view==LOOSE and (whole:=as_body(path,big)): parts=whole
        elif view==LOOSE:
            i=ink(big or path); a=np.asarray(i,float); on=a[...,3]>100
            if (np.ptp(a[...,:3],axis=2)[on]>40).mean()<.03: q=tone(a[...,3]/255*(1-a[...,:3].mean(2)/255).clip(0,1)**.5)
            else: a[...,3]*=.88; q=Image.fromarray(a.astype('uint8'))
            parts=[(q,(.5,.5,.35,.35))]
        else: parts=on_template(path,view)
        for i,(q,rect,*own) in enumerate(parts):
            view_=own[0] if own else view
            place=SIDES.index(view_) if view_ in SIDES else -1; key_name=old.get((place,*('%.4f'%q for q in rect))) or next(n for j in range(i,20) if (n:=job_name+(f'_{j}' if j else '')) not in old.values() and all(n!=t['file'] for t in made))
            key=store(q,key_name); open(os.path.join(OUT,key+'.rgba'),'wb').write(q.resize((384,384),Image.LANCZOS).tobytes())
            made.append(dict(file=key_name,key=key,view=place,rect=rect,name=name)|({'body':BODY_LOOK} if own else {})|({'small':1} if big=='' else {}))
        return made
    except Bad as e: return f'{view} / {os.path.basename(path)}: {e}'
    except Exception as e: return f'{view} / {os.path.basename(path)}: '+(f'could not be opened ({e})' if EN else f'не открылась ({e})')
def sheet(items):
    f=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',22); n=min(6,max(1,len(items))); W=Image.new('RGB',(n*300,(len(items)+n-1)//n*400),'white')
    for i,t in enumerate(items):
        q=Image.open(os.path.join(OUT,t['file']+'.png')); x,y=i%n*300,i//n*400
        if 0<=t['view']<len(VIEWS):
            b=Image.open(os.path.join(ROOT,nm('Шаблоны'),nm(VIEWS[t['view']])+nm(' (чистый, для генератора).png'))).convert('RGB'); s=b.width; cx,cy,w,h=t['rect']; q=q.resize((round(w*s),round(h*s)),Image.LANCZOS); b.paste(q,(round((cx-w/2)*s),round((cy-h/2)*s)),q)
        else: b=Image.new('RGB',(1024,1024),(196,150,120)); b.paste(q,(0,0),q)
        b.thumbnail((290,360),Image.LANCZOS); W.paste(b,(x+5,y+5)); ImageDraw.Draw(W).text((x+8,y+370),t['name'][:24],font=f,fill=(40,30,30))
    W.save(os.path.join(ROOT,nm('Что получилось.png')))
PLAIN=re.compile(r'(без (названия|имени)|изображение|картинка|снимок|фото|images?|photo|picture|unnamed|untitled|download|screenshot|chatgpt image|img|pxl|maxresdefault|тату \d+ \()(?![a-zа-яё])|[0-9a-f]{16,}|[\d_\- ()]+$',re.I)
def rename(): # names a browser gives come again and again: such a file gets a name of its own, so that the next one fits into the folder. The tattoo stays the same: it goes by the picture, not by the name
    for v in (LOOSE,ASIS,BODY):
        d=os.path.join(ROOT,nm(v)); have=[f.lower() for x in map(nm,(LOOSE,ASIS,BODY)) if os.path.isdir(os.path.join(ROOT,x)) for f in os.listdir(os.path.join(ROOT,x))]; n=max([int(m[1]) for f in have if (m:=re.match(r'(?:тату|tattoo) (\d+)\.',f))],default=0)
        for f in sorted(os.listdir(d),key=lambda f:os.path.getmtime(os.path.join(d,f))) if os.path.isdir(d) else []:
            e=os.path.splitext(f)[1]
            if e.lower() in KINDS and PLAIN.match(f[:-len(e)]):
                n+=1
                try: os.rename(os.path.join(d,f),os.path.join(d,f'{"Tattoo" if ENGLISH else "Тату"} {n:03}{e}'))
                except OSError as x: print('Could not be renamed:' if EN else 'Не переименовалась:',f,x)
def kept(record,n): # a picture is stored in copies, each half as large as the one before. Its record tells how many of them, the smallest first, the game always keeps; a tattoo on the skin was seen to be drawn from those alone. The game's own number stands for 128 dots
    a,b=struct.unpack_from('<2I',record); every=(a>>28)+(b&7); n=min(n,every); return struct.pack('<2I',a&0xFFFFFFF|n<<28,b&~7|every-n)+record[8:]
def sharpen(items): # a whole body: all copies; a small tattoo: 8, up to 512 dots, enough for it and lighter on the graphics card
    for t in items:
        out=os.path.join(OUT,t['file']+'.dgtex')
        if not os.path.isfile(out): continue
        with open(out,'r+b') as f:
            f.seek(24); was=f.read(16); now=kept(was,15 if 'body' in t else 8)
            if now!=was: f.seek(24); f.write(now)
def spares(): # the game reads its list of textures only at its start: these wait in it, and the menu puts a new picture into one
    keys=[]; import dgtex
    like=next((os.path.join(OUT,f) for f in sorted(os.listdir(OUT)) if re.fullmatch(r'mt_[0-9a-f]{12}(_\d)?\.dgtex',f) and Image.open(os.path.join(OUT,f[:-6]+'.png')).width==1024),None)
    if not like: return
    t=dgtex.read_dgtex(like); t['record']=kept(t['record'],6); pool=None; size=len(t['data'])
    for n in range(SPARES):
        out=os.path.join(OUT,f'mt_spare_{n:02}.dgtex'); data=(np.arange(size//8,dtype='<u8')+np.uint64(0x5441545F00000000+(n<<40))).tobytes()
        try: o=dgtex.read_dgtex(out); same=o['data']==data and o['record']==t['record']
        except (OSError,ValueError): same=False
        if not same:
            if not pool:
                import ttpf; pool=ttpf.read_pool_directory(__import__('pathlib').Path(POOL))
            _,key,_=dgtex.allocate_add_name(f'mt_spare_{n:02}',pool,t['pool_rel'])
            dgtex.write_dgtex(out,action=dgtex.ADD,key=key,record=t['record'],align=t['align'],pool_rel=t['pool_rel'],data=data,pieces=t['pieces']); o=dgtex.read_dgtex(out)
        keys.append(o['key'])
    assert len(set(keys))==SPARES; open(os.path.join(OUT,'free.txt'),'w',newline='\n').write(''.join('%016X\n'%k for k in keys))
def main():
    run=subprocess.run(['tasklist','/fo','csv','/nh'],capture_output=True).stdout.lower()
    if not LIVE and not os.environ.get('TATTOO_OUT') and any(p in run for p in (b'"tequila.exe',b'"vodka.exe',b'"vodka-continued.exe',b'"hustler',b'"tequila-native')): print('Close the game first, then run this again.' if EN else 'Сначала закрой игру, потом запусти ещё раз.'); return 1
    if not os.path.isfile(POOL): find_game()
    if not os.path.isfile(POOL): print('The game files were not found:' if EN else 'Не нашёл файлы игры:',POOL); return 1
    os.makedirs(OUT,exist_ok=True); state=os.path.join(OUT,'made.json'); old={}
    try:
        for t in json.load(open(state,encoding='utf-8')): old.setdefault(t['file'][:15],[]).append(t) # mt_ and 12 signs, then the number of the part
    except (OSError,ValueError): pass
    os.makedirs(os.path.join(ROOT,nm(BODY)),exist_ok=True); rename(); jobs=[]
    for v in VIEWS+[LOOSE,ASIS,BODY]:
        for p in sorted(glob.glob(os.path.join(glob.escape(os.path.join(ROOT,nm(v))),'*'))):
            if p.lower().endswith(KINDS):
                if hashlib.sha1(open(p,'rb').read()).hexdigest() in NEVER: print('Not added:' if EN else 'Не добавляю:',os.path.basename(p)); continue
                name=re.sub(r'\s+',' ',os.path.splitext(os.path.basename(p))[0]).strip(); jobs.append((p,v,name,'mt_'+hashlib.sha1(open(p,'rb').read()+(f'{v}|{LOOK}'+'|4'*(v=='Руки')).encode()).hexdigest()[:12]))
    have={k for k,l in old.items() if all(os.path.isfile(os.path.join(OUT,f)) for t in l for f in (t['file']+'.dgtex',t['file']+'.png',t['key']+'.rgba'))}
    again={k for k in have if not LIVE and ('body' in old[k][0] or len({t['view'] for t in old[k]})>1) and any(t.get('body')!=BODY_LOOK for t in old[k]) or not LIVE and old[k][0].get('small')}; have-=again # a whole body cut the old way is cut anew, under the same names: a worn one stays on
    todo={j[3]:j for j in jobs if j[3] not in have}
    if todo: print('Pictures to prepare:' if EN else 'Готовлю картинок:',len(todo))
    made={}; big=enlarge(todo)
    if todo:
        with ProcessPoolExecutor(min(len(todo),4 if big and any(big.values()) else 12,max(1,(os.cpu_count() or 2)//2)),initializer=begin,initargs=(POOL,)) as ex: made=dict(zip(todo,ex.map(convert,[(*j,big.get(k),*([old[k]] if k in again else [])) for k,j in todo.items()])))
    items=[]; bad=[]; seen=set()
    for p,v,name,k in jobs:
        if k in seen: continue
        seen.add(k); t=made.get(k) or old[k]
        if isinstance(t,str) and k in again: bad.append(t); t=old[k] # the old one is better than none
        if isinstance(t,str): bad.append(t)
        else:
            if len(t)>1 and any(i['name']==name and i['view']>=0 for i in items) and v in (BODY,LOOSE): name+=' (full body)' if EN else ' (всё тело)' # the menu puts one name together
            items+=[dict(q,name=name) for q in t]
    if LIVE: items+=[t for k,l in old.items() if k not in seen for t in l] # their files may be gone from the folder, the game still shows them
    keep={t['file'] for t in items}; keys={t['key'] for t in items}; assert len(keys)==len(items)
    for f in os.listdir(OUT) if not LIVE else (): # only what this program made itself
        s,e=os.path.splitext(f)
        if (re.fullmatch(r'mt_[0-9a-f]{12}(_\d)?',s) and e in('.dgtex','.png') and s not in keep) or (re.fullmatch(r'mt_[0-9a-f]{12}(_\d)?g',s) and e in('.dgtex','.png') and s[:-1] not in keep) or (e=='.rgba' and re.fullmatch('[0-9A-F]{16}',s) and s not in keys): os.remove(os.path.join(OUT,f))
    look=[t for t in items if 'grey' not in t or t['grey'] and not os.path.isfile(os.path.join(OUT,t['file']+'g.dgtex'))]
    if look:
        with ProcessPoolExecutor(min(len(look),12,max(1,(os.cpu_count() or 2)//2)),initializer=begin,initargs=(POOL,)) as ex:
            for t,k in zip(look,ex.map(grey_copy,[t['file'] for t in look])): t['grey']=k
    copies=[dict(t,file=t['file']+'g',key=t['grey']) for t in items if t['grey']]
    sharpen(items+copies)
    json.dump(items,open(state,'w',encoding='utf-8'),ensure_ascii=False,indent=1)
    lines=lambda n,l: (open(os.path.join(OUT,n+'.new'),'w',encoding='utf-8',newline='\n').write(''.join(x+'\n' for x in l)),os.replace(os.path.join(OUT,n+'.new'),os.path.join(OUT,n))) # whole at once: the menu may be reading
    lines('grey.txt',[t['key']+'\t'+t['grey'] for t in items if t['grey']])
    lines('files.txt',[t['key']+'\t'+t['file'] for t in items])
    if not LIVE:
        spares()
        for n in ('views.bin','body.bin','body_jason.bin'):
            v=open(os.path.join(HERE,n),'rb').read(); open(os.path.join(OUT,n),'wb').write(v)
    lines('list.txt',['\t'.join([t['key'],str(t['view']),*('%.5f'%q for q in t['rect']),t['name']]+[t['file'][:15]]*('body' in t)) for t in items]) # the last: these are one tattoo, out of one picture
    if items and len(sys.argv)<2: sheet(items) # the menus do without it
    print(f'\nDone. Tattoos in the game: {len(items)}, new: {len(todo)-len(bad)}. See "{nm("Что получилось.png")}".' if EN else f'\nГотово. Тату в игре: {len(items)}, новых: {len(todo)-len(bad)}. Посмотри «Что получилось.png».')
    for b in bad: print('Failed:' if EN else 'Не получилось:',b)
    return 1 if bad else 0
if __name__=='__main__': multiprocessing.freeze_support(); sys.exit(main())
