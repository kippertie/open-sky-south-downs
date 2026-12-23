"""Distant terrain and coast beyond the flight area, in British National Grid.

Usage: Skyline.py SURVEY OUTPUT
SURVEY/s2024.tif and class24.tif are 30UXB TCI and SCL, also used in Northern.py.
SURVEY/rim/ contains OS Terrain 50 grid terr50.zip and 30UYB and 31UCS as
{tile}.tif and {tile}.scl.tif for the same 29 July 2024 Sentinel-2B pass.
Public OS downloads API product Terrain50, format ASCII Grid and GML (Grid).
Sentinel-2 COGs via Earth Search, collection sentinel-2-l2a.
"""
from pathlib import Path
import io,sys,struct,zipfile
import cv2,numpy as np,rasterio as rio
from rasterio.warp import reproject,Resampling
from rasterio.transform import Affine
from PIL import Image
survey,output=map(Path,sys.argv[1:3])
rim=survey/'rim'
cv2.setNumThreads(1)
X,Y=442000,74400
W,H=144000,96000
def heights():
    # Input tiles are 200 x 200 cell-centred, metres ODN and north-up.
    # Unlisted grid squares in the Channel have no dry land.
    z=np.zeros((2200,3000),'f4')
    count=0
    with zipfile.ZipFile(rim/'terr50.zip') as package:
        for key in package.namelist():
            if key[:8] not in ['data/su/','data/sz/','data/tv/','data/tq/'] or not key.endswith('.zip'):continue
            with zipfile.ZipFile(io.BytesIO(package.read(key))) as tile:
                f=next(k for k in tile.namelist() if k.lower().endswith('.asc'))
                with tile.open(f) as fp:
                    info=dict(fp.readline().decode().strip().split() for _ in range(5))
                    assert info['ncols']==info['nrows']=='200' and float(info['cellsize'])==50
                    x=int((float(info['xllcorner'])-440000)/50)
                    y=int((float(info['yllcorner'])-70000)/50)
                    if 0<=x<3000 and 0<=y<2200:
                        block=np.fromstring(fp.read().decode('ascii'),sep=' ',dtype='f4').reshape(200,200)
                        z[y:y+200,x:x+200]=block[::-1]
                        count+=1
    assert count>110 and z.max()<350. and z.min()>-50.
    z=cv2.blur(z,(2,2))[88:88+H//50+1,40:40+W//50+1].clip(0.,350.)
    # Mean of the four adjacent posts at a shared corner.
    print('OS 50m squares',count,'range',z.min(),z.max(),'shape',z.shape,flush=True)
    with (output/'Skyline.bin').open('wb') as file:
        file.write(struct.pack('<8s5i',b'SDHILL01',X,Y,50,z.shape[1],z.shape[0]))
        file.write(np.rint(10*z).astype('<i2').tobytes())
    return z
def composite():
    # Full backdrop is 4608 columns E-W by 3072 rows north-down. The
    # extra channel maps saltwater distance for the southern 36 km.
    scale=31.25
    shape=(int(H/scale),int(W/scale))
    transform=Affine(scale,0,X,0,-scale,Y+H)
    def project(path,visual):
        with rio.open(path) as d:
            out=np.zeros((3,*shape) if visual else shape,'u1')
            reproject(rio.band(d,[1,2,3] if visual else 1),out,dst_crs='EPSG:27700',
                      dst_transform=transform,resampling=Resampling.bilinear if visual else Resampling.nearest,
                      src_nodata=0,dst_nodata=0,warp_mem_limit=56)
        return out
    colour=np.zeros((3,*shape),'u1')
    classification=np.zeros(shape,'u1')
    with rio.Env(GDAL_CACHEMAX=60000000):
        for a,b in [(survey/'s2024.tif',survey/'class24.tif'),
                    (rim/'30UYB.tif',rim/'30UYB.scl.tif'),(rim/'31UCS.tif',rim/'31UCS.scl.tif')]:
            rgb=project(a,True)
            scl=project(b,False)
            valid=(scl>0)&(rgb.max(axis=0)>0)
            use=valid&((classification==0)|np.isin(classification,[3,8,9,10]))
            print(a.name,valid.sum(),use.sum(),flush=True)
            classification[use]=scl[use]
            for k in range(3):colour[k][use]=rgb[k][use]
            del rgb
    print('classification',np.bincount(classification.ravel()),flush=True)
    missing=classification==0
    assert np.mean(missing)<.015
    if missing.any():
        y,x=np.where(missing)
        print('void',x.min(),x.max(),y.min(),y.max())
        from scipy.ndimage import distance_transform_edt
        near=distance_transform_edt(missing,return_distances=False,return_indices=True)
        for k in range(3):colour[k][missing]=colour[k][near[0][missing],near[1][missing]]
        classification[missing]=classification[near[0][missing],near[1][missing]]
        del near
    return colour,classification
def grade(rgb,labels,z):
    # Channel islands and inlets come from spectral water and a terrain
    # veto. Preserve narrow land. Do not treat every dark crop as water.
    sea=(labels[-1152:]==6).astype('u1')
    elev=cv2.resize(z[::-1],(4608,3072),interpolation=cv2.INTER_LINEAR)[-1152:]
    sea=cv2.morphologyEx(sea,cv2.MORPH_CLOSE,np.ones((5,5),'u1'))
    sea[elev>2.6]=0
    n,ids,stats,_=cv2.connectedComponentsWithStats(sea,connectivity=8)
    sea*=np.uint8(stats[ids,cv2.CC_STAT_AREA]>3300)
    distance=cv2.distanceTransform(sea,cv2.DIST_L2,5)
    # Gaussian to keep the outer edge smooth down to single screen pixels.
    volume=cv2.GaussianBlur(np.minimum(distance,21.),(5,5),.95)
    support=np.rint(volume*(255./21.)).astype('u1')
    support[:10]=0
    Image.fromarray(support).save(output/'Channel.png',optimize=True)
    print('Salt water km²',sea.sum()*.03125**2,'interior',np.count_nonzero(support==255)*.03125**2)
    cloud=np.isin(labels,[3,8,9,10,11]).astype('u1')
    bad=cv2.dilate(cloud,np.ones((3,3),'u1'))
    # Interpret the outlying terrain using the same reflectance range as
    # the Lasham survey. Local interpolation fills isolated cloud detections.
    levels=[0,30,50,65,80,100,125,160,205,255]
    curves=[[18,54,87,111,132,155,175,196,218,235],
            [16,44,72,97,122,151,173,194,219,239],
            [17,49,73,90,102,121,145,171,203,226]]
    for k in range(3):
        t=np.interp(range(256),levels,curves[k]).round().astype('u1')
        rgb[k]=cv2.inpaint(t[rgb[k]],bad,3,cv2.INPAINT_TELEA)
    base=rgb.transpose((1,2,0)).copy()
    # Compare a two-kilometre strip inside the existing scenery, excluding
    # sea, the shaded surface under crops and the club atlas. Retain local
    # warmth near Lasham and the original survey palette along the Downs.
    original=np.array(Image.open(Path(__file__).resolve().parents[1]/'Data'/'Summer.jpg').convert('RGB'))
    original=cv2.resize(original,(3456,1280),interpolation=cv2.INTER_AREA)
    aux=base[1229:2509,576:4032]
    mask=(labels[1229:2509,576:4032]==4)|(labels[1229:2509,576:4032]==5)
    mask[64:-64,64:-64]=False
    p=[.4,3,10,28,50,72,90,98,99.88]
    weight=np.clip((np.arange(3072,dtype='f4')-1150.)/149.,0.,1.)[:,None]
    for k in range(3):
        near=np.percentile(original[:,:,k][mask],p)
        out=np.percentile(aux[:,:,k][mask],p)
        print('Grade',k,'base',near.round(1),'far',out.round(1))
        lut=np.interp(range(256),[0,*out,255],[0,*near,255])
        layer=base[:,:,k]
        base[:,:,k]=np.rint(layer*(1.-weight)+weight*lut[layer])
    # Only the outward-facing shoreline uses this water tint. Far shore
    # boundaries are still observed, in particular across the Solent.
    tint=np.array([49,82,96],'f4')
    blend=(.45*sea+.41*support/255.)[:,:,None]
    base[-1152:]=base[-1152:]*(1.-blend)+tint*blend
    out=cv2.addWeighted(base,1.51,cv2.GaussianBlur(base,(7,7),1.23),-.51,0)
    Image.fromarray(out).save(output/'Skyline.jpg',quality=94,subsampling=0,optimize=True)
def render():
    if '--cached' in sys.argv:
        data=np.load(rim/'mosaic.npz')
        grade(data['rgb'],data['labels'],data['z'])
    else:
        z=heights()
        rgb,labels=composite()
        np.savez(rim/'mosaic.npz',rgb=rgb,labels=labels,z=z)
        grade(rgb,labels,z)
if __name__=='__main__':render()
