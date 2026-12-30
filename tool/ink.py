# Any picture -> a square 1024 tattoo: real transparency is kept, a light (or painted checkerboard) background becomes none.
import sys,numpy as np
from PIL import Image
def ink(src):
    a=np.asarray(Image.open(src).convert('RGBA'),float).copy(); op=a[...,3:]/255
    grey=(np.ptp(a[...,:3],axis=2)*op[...,0]>40).mean()<.002
    if grey or op.min()>.98: # black and white, or no transparency at all: on white paper, the darker the more ink
        a[...,:3]=a[...,:3]*op+255*(1-op); l=a[...,:3]@[.299,.587,.114]
        edge=np.concatenate([l[:4].ravel(),l[-4:].ravel(),l[:,:4].ravel(),l[:,-4:].ravel()]); bg=np.median(edge)
        if 60<bg<250 and (abs(edge-bg)<12).mean()>.8: l=np.minimum(l*255/bg,255) # an even grey sheet counts as white paper
        al=np.clip((200-l)/(200-60),0,1)
        for A in (al,al.T): # a thin line along the border, apart from everything else, is the edge of the sheet and not the drawing
            c=np.pad((A>.05).mean(1),9); m=max(1,len(A)//25)
            for x in [*range(m),*range(len(A)-m,len(A))]:
                if c[x+9]>.15 and min(c[x:x+9])<.05 and min(c[x+10:x+19])<.05: A[max(0,x-2):x+3]=0
        k=np.maximum(al,1e-3)[...,None]; a[...,:3]=12 if grey else np.clip((a[...,:3]-250*(1-k))/k,0,255); a[...,3]=al*255
    im=Image.fromarray(a.round().astype('uint8')); im=im.crop(im.getchannel('A').point(lambda v:255*(v>12)).getbbox())
    s=int(max(im.size)*1.06); q=Image.new('RGBA',(s,s),(0,0,0,0)); q.paste(im,((s-im.width)//2,(s-im.height)//2))
    return q.resize((1024,1024),Image.LANCZOS)
if __name__=='__main__':
    im=ink(sys.argv[1]); im.save(sys.argv[2]); bg=Image.new('RGB',(1024,1024),(196,150,120)); bg.paste(im,(0,0),im); bg.resize((640,640)).save(sys.argv[3])
    a=np.asarray(im); assert (a[:8,:,3]==0).all() and (a[...,3]>250).any(); print('ink share',(a[...,3]>128).mean().round(3))
