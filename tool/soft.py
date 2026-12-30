# A drawing -> tattoo ink as the game's own have it: blue-grey, see-through, a soft edge, and large solid areas thinned out.
import sys,numpy as np
from PIL import Image,ImageFilter
from ink import ink
def blur(a,r): return np.asarray(Image.fromarray((a*255).astype('uint8')).filter(ImageFilter.GaussianBlur(r)),float)/255
def soft(src): return tone(np.asarray(ink(src))[...,3]/255.)
def tone(a): # a: how much ink, 1024x1024, 0..1
    solid=np.clip((blur(a,14)-.45)/.4,0,1)                  # 1 deep inside a filled area, 0 on lines
    a=a*(.88-.42*solid)
    a=np.maximum(a,.30*blur(a,5))                             # the ink's spread under the skin
    e=np.minimum(np.minimum(*np.ogrid[:1024,:1024]),np.minimum(1023-np.ogrid[:1024,:1024][0],1023-np.ogrid[:1024,:1024][1])); a=a*np.clip(e/10,0,1)
    o=np.empty((1024,1024,4),'uint8'); o[...,:3]=(34,46,58); o[...,3]=(a*255).round(); return Image.fromarray(o)
if __name__=='__main__':
    im=soft(sys.argv[1]); im.save(sys.argv[2]); bg=Image.new('RGB',(1024,1024),(196,150,120)); bg.paste(im,(0,0),im); bg.resize((640,640),Image.LANCZOS).save(sys.argv[3])
    a=np.asarray(im)[...,3]/255.; k=a[a>.05]; assert a[:3].max()<.1 and a.max()<.95; print(sys.argv[1][-14:],'covers',(a>.1).mean().round(2),'median',np.median(k).round(2),'dense',(k>.7).mean().round(2))
