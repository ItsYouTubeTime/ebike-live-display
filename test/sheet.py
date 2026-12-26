from PIL import Image
import glob
fs=sorted(glob.glob('out/*.ppm'));print(len(fs))
for k in range(0,len(fs),8):
    im=Image.new('RGB',(4*470,2*620),(90,90,90))
    for i,f in enumerate(fs[k:k+8]): im.paste(Image.open(f),(10+(i%4)*470,10+(i//4)*620))
    im.save(f'out/sheet{k//8}.png')
