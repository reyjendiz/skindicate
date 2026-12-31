# Pictures in the folders next to "_tool" -> tattoos in the game. Started by the .cmd file; the game must be closed.
import os,sys,re,glob,json,hashlib,subprocess,time,io,contextlib,functools,multiprocessing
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
VIEWS=['Спина','Перед','Ноги сзади','Ноги спереди','Руки']; LOOSE='Без места'; BODY='Всё тело'; WHO=('Люсия','Джейсон'); ASIS='Без места (как есть)'; KINDS=('.png','.webp','.jpg','.jpeg','.bmp'); LOOK=4; EN=bool(os.environ.get('TATTOO_EN')) or FROZEN and __import__('ctypes').windll.kernel32.GetUserDefaultUILanguage()&0x3ff not in (0x19,0x22) # EN
BODY_LOOK=2                                              # goes up when whole bodies are cut in a new way: those made before are made again
LIVE='live' in sys.argv[1:]                                     # started by the menu itself while the game may run: new ones are only added, nothing goes
SPARES=40                                                      # places for pictures that come while the game runs, 1.4 MB each
NEVER=set(open(os.path.join(HERE,'never.txt')).read().split()) if os.path.isfile(os.path.join(HERE,'never.txt')) else set() # SHA-1 of pictures that are never made into a tattoo
class Bad(Exception): pass
ENGLISH=os.path.isdir(os.path.join(ROOT,'Any place'))            # the folders' names on the disk; inside they keep the names above
NAMES={'Спина':'Back','Перед':'Front','Ноги сзади':'Legs back','Ноги спереди':'Legs front','Руки':'Arms','Без места':'Any place','Без места (как есть)':'Any place (as is)','Всё тело':'Whole body','Шаблоны':'Templates','Тело Люсия.png':'Body Lucia.png','Тело Джейсон.png':'Body Jason.png','Что получилось.png':'Result.png',' (чистый, для генератора).png':' (clean).png',' (с подписями).png':' (labels).png'}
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
def align(im,T): # generators redraw the figure a little larger, smaller or aside: put it back over the template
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
    if (body(T,128)!=body(im,128)).mean()>.6*body(T,128).mean(): return im   # no figure on it, only a drawing
    _,k,dx,dy=search(128,np.arange(.88,1.13,.03),0,0,10,2); e,k,dx,dy=search(512,k+np.arange(-.02,.021,.005),dx*4,dy*4,8,2); e,k,dx,dy=search(512,[k],dx,dy,2,1)
    W,H=T.size; s=W/512; ax=im.width/W; ay=im.height/H
    return im.transform((W,H),Image.AFFINE,(k*ax,0,((1-k)*W/2+dx*s)*ax,0,k*ay,((1-k)*H/2+dy*s)*ay),Image.BICUBIC,fillcolor=(255,255,255,0))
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
def figures(im): # the two figures of a sheet, front and back, whatever is round them: their rectangles, or nothing
    n=768; q=im.convert('RGB').resize((n,max(1,round(n*im.height/im.width))),Image.BOX); a=np.asarray(q,float); h=len(a)
    rim=np.concatenate([a[:3].reshape(-1,3),a[-3:].reshape(-1,3),a[:,:3].reshape(-1,3),a[:,-3:].reshape(-1,3)]); on=np.abs(a-np.median(rim,0)).max(2)>12; out=[]
    for x0,x1 in ((0,n//2),(n//2,n)): # the largest piece in each half
        m=on[:,x0:x1]; lab=pieces(m); k=np.bincount(lab[m]) if m.any() else [0]
        if max(k)<.02*m.size: return None
        y,x=np.nonzero(lab==np.argmax(k)); out.append(((x.min()+x0)/n,y.min()/h,(x.max()+1+x0)/n,(y.max()+1)/h))
    size=[((b[2]-b[0])*im.width,(b[3]-b[1])*im.height) for b in out]
    return out if all(.55<w/k<.85 and b[3]-b[1]>.45 for (w,k),b in zip(size,out)) and .8<size[0][1]/size[1][1]<1.25 else None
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
def on_body(path): # one drawing over the whole body, on "Тело ….png": cut into the pictures of a set
    im=Image.open(path).convert('RGBA'); white=Image.new('RGBA',im.size,'white'); white.alpha_composite(im); im=white.convert('RGB'); at_=figures(im); best=None; P=(1536,2048)
    a=np.asarray(im,float); rim=np.median(np.concatenate([a[:4].reshape(-1,3),a[-4:].reshape(-1,3),a[:,:4].reshape(-1,3),a[:,-4:].reshape(-1,3)]),0) # its paper made white: a generator tints it
    if rim.min()>170: im=Image.fromarray((a*(255/rim)+(rim.min()<254)*4).clip(0,255).astype('uint8'))
    if not at_: raise Bad('two whole figures side by side are needed, front and back, as on the template "Тело ….png"' if EN else 'нужны две фигуры целиком рядом, спереди и сзади, как на разметке «Тело ….png»')
    for who in WHO:
        T=Image.open(os.path.join(ROOT,nm('Шаблоны'),nm(f'Тело {who}.png'))).convert('RGB'); half=[]; off=[]
        for i,(b,t) in enumerate(zip(at_,figures(T))):
            t=(t[0]*T.width-i*P[0],t[1]*P[1],t[2]*T.width-i*P[0],t[3]*P[1]); b=(b[0]*im.width,b[1]*im.height,b[2]*im.width,b[3]*im.height); kx,ky=(b[2]-b[0])/(t[2]-t[0]),(b[3]-b[1])/(t[3]-t[1])
            if not .85<kx/ky<1.18: break
            q=im.transform(P,Image.AFFINE,(kx,0,b[0]-t[0]*kx,0,ky,b[1]-t[1]*ky),Image.BICUBIC,fillcolor='white'); one=T.crop((i*P[0],0,(i+1)*P[0],P[1])); q=align(q.convert('RGBA'),one); w=Image.new('RGBA',P,'white'); w.alpha_composite(q); q=w.convert('RGB')
            solid=lambda v:np.asarray(v.resize((384,512),Image.BOX)).min(2)<244
            half.append(q); off.append((solid(q)!=solid(one)).sum()/solid(one).sum())
        if len(half)==2 and (not best or max(off)<best[0]): best=max(off),who,T,half
    if not best or best[0]>.22: raise Bad('the figures have changed too much, ask to keep them as on the template' if EN else 'фигуры слишком изменились, попроси оставить их как на разметке')
    _,who,T,half=best; c=np.concatenate([np.asarray(h,float) for h in half],1); H,W=c.shape[:2]
    b=np.asarray(T,float); body=b.min(2)<244; plain=np.abs(b-(236,225,216)).max(2)<3; shift=np.median((c-b)[plain&(c.min(2)>150)],0).clip(-40,40) if (plain&(c.min(2)>150)).sum()>5000 else 0 # the skin's colour, as the generator made it
    def times(q,f,n):
        for _ in range(n): q=q.filter(f)
        return q
    near=lambda f:np.asarray(times(T.resize((W//2,H//2),Image.NEAREST),f,3).resize((W,H),Image.NEAREST),float)+shift
    small=lambda m:Image.fromarray((m*255).astype('uint8')).resize((W//2,H//2),Image.BOX).point(lambda v:255*(v>127)); deep=np.asarray(times(small(body),ImageFilter.MinFilter(3),12)); own=Image.fromarray(np.maximum(np.asarray(small(c.min(2)<244)),deep))
    body=np.asarray(times(own,ImageFilter.MinFilter(3),4).filter(ImageFilter.GaussianBlur(1)).resize((W,H),Image.BILINEAR),float)/255*body # the outline as it was drawn anew is no tattoo either
    dark=(near(ImageFilter.MinFilter(3))-c).max(2); light=(c-near(ImageFilter.MaxFilter(3))).max(2); op=((np.maximum(dark,light)-24)/70).clip(0,1)*body; grey=(np.ptp(c,axis=2)[op>.4]>45).mean()<.03 if (op>.4).any() else True
    if grey: op=((dark-16)/165).clip(0,1)**.85*body                 # white in a black and white drawing is bare skin; its shades stay shades
    q=np.asarray(Image.fromarray((op*255).astype('uint8')).resize((768,512),Image.BOX).filter(ImageFilter.MaxFilter(7)))>50; lab=pieces(q); k=np.bincount(lab.ravel())[lab] # specks with nothing round them: rests of the outline
    op=op*(np.asarray(Image.fromarray(((q&(k<130))*255).astype('uint8')).resize((W,H)))<128)
    M=np.load(os.path.join(HERE,'body_map.npz')); field=lambda n,by:np.cumsum(M[f'{who}_{n}'],1,'uint16').astype('float32')/by; out=[]
    def take(A,x,y,back): # the drawing at places of one figure's half of the sheet; the back's is a mirror image
        x=(W-x if back else x)-.5; y=y-.5; x,y=x.clip(0,W-1.01),y.clip(0,H-1.01); x0,y0=x.astype(int),y.astype(int); fx,fy=x-x0,y-y0
        return A[y0,x0]*(1-fx)*(1-fy)+A[y0,x0+1]*fx*(1-fy)+A[y0+1,x0]*(1-fx)*fy+A[y0+1,x0+1]*fx*fy
    past=float(M['past']); along=M[f'{who}_along']/127*float(M['row']); cut,move=seam(op,field('strip',16),M[f'{who}_have'],along,take); n=np.arange(len(cut))
    for k in range(8):
        def big(A): # between the map's points, except where it jumps
            f=Image.fromarray(A); a,n=(np.asarray(f.resize((1024,1024),m)) for m in (Image.BILINEAR,Image.NEAREST)); return np.where(np.abs(a-n)>(np.ptp(A)*.013),n,a)
        xy=field(f'{k}_xy',16); f0,f1,b0,b1=(big(xy[...,j]) for j in range(4)); c_=big(field(f'{k}_side',30000)-1); row=big(field(f'{k}_row',8)); wt=np.asarray(Image.fromarray(M[f'{who}_{k}_w']).resize((1024,1024),Image.BILINEAR),float)/255
        on=lambda v:np.interp(row,n,v); d=on(move)*np.asarray(Image.fromarray(M[f'{who}_{k}_go']).resize((1024,1024),Image.BILINEAR),float)/255; dx,dy=d*on(along[:,0]),d*on(along[:,1]); f0,f1,b0,b1=f0+dx,f1+dy,b0-dx,b1-dy
        t=((c_/past-on(cut))/.16+.5).clip(0,1); t=np.where(c_>=past,1,np.where(c_<=-past,0,t)); both=lambda A:take(A,f0,f1,0)*t+take(A,b0,b1,1)*(1-t)
        A=both(op); q=np.asarray(colours(A,None if grey else [both(c[...,i]*op) for i in range(3)],grey,shades)).copy(); a=q[...,3]/255; q[...,3]=((1-(1-a)**wt)*255).round() # two pictures over each other make the whole again
        if (q[...,3]>70).mean()<.0004: continue
        out.append((Image.fromarray(q),tuple(map(float,M[f'{who}_{k}_rect'][1:])),VIEWS[int(M[f'{who}_{k}_rect'][0])]))
    if not out: raise Bad('nothing is drawn on it' if EN else 'на картинке ничего не нарисовано')
    return out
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
def shades(a): # of a drawing with shades of its own, over the whole body: they stay as they are, only a little spread under the skin
    return np.maximum(a*.85,.2*blur(a,4))
def colours(A,c,grey,ton=None): # c: the colours times how solid they are
    if grey and ton: o=np.empty((1024,1024,4),'uint8'); o[...,:3]=(34,46,58); o[...,3]=(ton(A)*255).round(); return Image.fromarray(o)
    if grey: return tone(A)
    o=np.empty((1024,1024,4),'uint8'); o[...,3]=A*.88*255
    for k in range(3): o[...,k]=(c[k]/np.maximum(A,.02)).clip(0,255)
    return Image.fromarray(o)
def cut_out(op,c,ink_,grey,flat):
    H,W=op.shape; y,x=np.flatnonzero(ink_.any(1)),np.flatnonzero(ink_.any(0)); x0,x1,y0,y1=x[0],x[-1]+1,y[0],y[-1]+1
    s=max(x1-x0,y1-y0); w=max(x1-x0,s*.25)*1.08; h=max(y1-y0,s*.25)*1.08; cx,cy=(x0+x1)/2,(y0+y1)/2 # room for a clear edge
    box=(cx-w/2,cy-h/2,cx+w/2,cy+h/2); cut=lambda A:np.asarray(Image.fromarray(A.astype('float32')).transform((1024,1024),Image.EXTENT,box,Image.BICUBIC,fillcolor=0)).clip(0,None)
    A=cut(op).clip(0,1)
    if grey and not flat: A=A*(1-cut(c.mean(2)*op)/255/np.maximum(A,.05)).clip(.0,1)
    return colours(A,None if grey else [cut(c[...,k]*op) for k in range(3)],grey),(cx/W,cy/W,w/W,h/W)
def as_body(path): # a full body sheet that went into the folder for loose drawings is told by its two figures
    try: return on_body(path)
    except Bad: return None
def begin(pool):
    global POOL; POOL=pool
def convert(job):
    path,view,name,job_name=job; made=[]
    try:
        if view==ASIS:
            q=Image.open(path).convert('RGBA'); q=q if q.size==(1024,1024) else ink(path); parts=[(q,(.5,.5,.35,.35))]
        elif view==BODY: parts=on_body(path)
        elif view==LOOSE and (whole:=as_body(path)): parts=whole
        elif view==LOOSE:
            i=ink(path); a=np.asarray(i,float); on=a[...,3]>100
            if (np.ptp(a[...,:3],axis=2)[on]>40).mean()<.03: q=tone(a[...,3]/255*(1-a[...,:3].mean(2)/255).clip(0,1)**.5)
            else: a[...,3]*=.88; q=Image.fromarray(a.astype('uint8'))
            parts=[(q,(.5,.5,.35,.35))]
        else: parts=on_template(path,view)
        for i,(q,rect,*own) in enumerate(parts):
            view_=own[0] if own else view
            key_name=job_name+(f'_{i}' if i else ''); png=os.path.join(OUT,key_name+'.png'); out=os.path.join(OUT,key_name+'.dgtex')
            q.save(png)
            said=io.StringIO()
            try:
                with contextlib.redirect_stdout(said): bad=stream_texture.main(['add','--pool',POOL,'--png',png,'--out',out,'--name',key_name,'--template','C54ED6CA2E49A756'])
            except SystemExit as e: bad=e
            m=re.search(r'key 0x([0-9A-F]{16})',said.getvalue())
            if bad or not m or int(m[1],16)&3!=2: raise Bad(('the game file could not be made: ' if EN else 'игровой файл не собрался: ')+str(bad or said.getvalue())[-300:])
            key=m[1]; open(os.path.join(OUT,key+'.rgba'),'wb').write(q.resize((384,384),Image.LANCZOS).tobytes())
            made.append(dict(file=key_name,key=key,view=VIEWS.index(view_) if view_ in VIEWS else -1,rect=rect,name=name)|({'body':BODY_LOOK} if own else {}))
        return made
    except Bad as e: return f'{view} / {os.path.basename(path)}: {e}'
    except Exception as e: return f'{view} / {os.path.basename(path)}: '+(f'could not be opened ({e})' if EN else f'не открылась ({e})')
def sheet(items):
    f=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',22); n=min(6,max(1,len(items))); W=Image.new('RGB',(n*300,(len(items)+n-1)//n*400),'white')
    for i,t in enumerate(items):
        q=Image.open(os.path.join(OUT,t['file']+'.png')); x,y=i%n*300,i//n*400
        if t['view']>=0:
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
def spares(): # the game reads its list of textures only at its start: these wait in it, and the menu puts a new picture into one
    keys=[]; import dgtex
    like=next((os.path.join(OUT,f) for f in sorted(os.listdir(OUT)) if re.fullmatch(r'mt_[0-9a-f]{12}(_\d)?\.dgtex',f)),None)
    if not like: return
    t=dgtex.read_dgtex(like); pool=None; size=len(t['data'])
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
    again={k for k in have if not LIVE and len({t['view'] for t in old[k]})>1 and any(t.get('body')!=BODY_LOOK for t in old[k])}; have-=again # a whole body cut the old way is cut anew, under the same names: a worn one stays on
    todo={j[3]:j for j in jobs if j[3] not in have}
    if todo: print('Pictures to prepare:' if EN else 'Готовлю картинок:',len(todo))
    made={}
    if todo:
        with ProcessPoolExecutor(min(len(todo),12,max(1,(os.cpu_count() or 2)//2)),initializer=begin,initargs=(POOL,)) as ex: made=dict(zip(todo,ex.map(convert,todo.values())))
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
        if (re.fullmatch(r'mt_[0-9a-f]{12}(_\d)?',s) and e in('.dgtex','.png') and s not in keep) or (e=='.rgba' and re.fullmatch('[0-9A-F]{16}',s) and s not in keys): os.remove(os.path.join(OUT,f))
    json.dump(items,open(state,'w',encoding='utf-8'),ensure_ascii=False,indent=1)
    lines=lambda n,l: (open(os.path.join(OUT,n+'.new'),'w',encoding='utf-8',newline='\n').write(''.join(x+'\n' for x in l)),os.replace(os.path.join(OUT,n+'.new'),os.path.join(OUT,n))) # whole at once: the menu may be reading
    lines('files.txt',[t['key']+'\t'+t['file'] for t in items])
    if not LIVE:
        spares()
        for n in ('views.bin','body.bin','body_jason.bin'):
            v=open(os.path.join(HERE,n),'rb').read(); open(os.path.join(OUT,n),'wb').write(v)
    lines('list.txt',['\t'.join([t['key'],str(t['view']),*('%.5f'%q for q in t['rect']),t['name']]) for t in items])
    if items and len(sys.argv)<2: sheet(items) # the menus do without it
    print(f'\nDone. Tattoos in the game: {len(items)}, new: {len(todo)-len(bad)}. See "{nm("Что получилось.png")}".' if EN else f'\nГотово. Тату в игре: {len(items)}, новых: {len(todo)-len(bad)}. Посмотри «Что получилось.png».')
    for b in bad: print('Failed:' if EN else 'Не получилось:',b)
    return 1 if bad else 0
if __name__=='__main__': multiprocessing.freeze_support(); sys.exit(main())
