"""Generic moored small craft on independently screened wet footprints.

Local axes run along the centreline towards the bow, positive to port.
The 11 stations stay inside the already checked hull polygon. The survey
records a berth or mooring, never a claim about a particular boat.
"""
from ..model import *
from ..members import beam
from .placement import _BODY
import zlib
IVORY=(217,218,208);METAL=(160,166,163);TEAK=(144,102,75)
COLOURS=((38,65,86),(48,95,114),(63,89,95),(154,68,52),(50,97,89),
         (62,79,112),(75,84,92),(116,59,57),(165,136,100))

def build(m,r):
    number=zlib.crc32(r['uid'].encode())
    def noise(key):return (zlib.crc32(bytes([key]),number)%1000)*.001
    x,y,A,L,W,H=(r[k]for k in ('easting','northing','heading_rad','length_m','beam_m','z'))
    u=cos(A);v=sin(A)
    def P(a,b,h):return (x+a*L*u-b*W*v,y+a*L*v+b*W*u,H+h)
    # Estimate the mix only in the absence of a mapped craft class.
    role=r['craft_class']
    if role=='small_craft':
        sheltered=r['water_kind']=='inland_surface_water'
        if L<5.45:role='launch'
        elif noise(3)<(.52 if sheltered else .71):role='sailing'
        elif noise(4)<.35 and L>7.3:role='fisher'
        else:role='cruiser'
    sloop=role=='sailing';openboat=role in ('launch','dinghy','paddle','rowing')
    fishing=role in ('fisher','small_fishing')
    dye=COLOURS[int(noise(23)*len(COLOURS))]
    cloth=COLOURS[int(noise(28)*(len(COLOURS)-1))]
    white=tone(IVORY,.881+noise(7)*.163)
    hull=dye if fishing or noise(31)<.22 else white
    waterline=(46,57,59) if hull==dye else dye
    deck=TEAK if noise(4)<.17 else tone(white,.849)
    height=.51 if openboat else min(1.16,.49+.054*L)
    if not sloop and not openboat:height+=.08
    # Rising bow, a shallow stern sheer and a tapered underwater chine.
    def rim(i):return height*(.904+.52*(i+.065)**2+.49*max(0.,i-.16))
    keel=[P(a*.91-.013,b*.64,-.475)for a,b in _BODY]
    stripe=[P(a*.98-.004,b*.898,.089)for a,b in _BODY]
    band=[P(a*.985-.003,b*.928,.196)for a,b in _BODY]
    up=[P(a*.998,b*.997,rim(a))for a,b in _BODY]
    def ring(lo,hi,colour,layer=LOCAL):
        for k in range(len(lo)):
            j=(k+1)%len(lo)
            m.face([lo[k],lo[j],hi[j],hi[k]],colour,RENDER,layer,base=2)
    ring(keel,stripe,(53,58,58));ring(stripe,band,waterline);ring(band,up,hull)
    middle=P(0,0,height*.92)
    for i,p in enumerate(up):
        q=up[(i+1)%len(up)]
        m.face([p,q,middle],deck,RENDER,LOCAL)
    def box(a,b,w,level,high,sign,colour,top,layer=LOCAL,inset=0.):
        def plan(l,r,v,h):
            return [P(l,sign-v,h),P(r,sign-v,h),P(r,sign+v,h),P(l,sign+v,h)]
        base=plan(a,b,w,level)
        roof=plan(a+inset,b-inset,w-inset,high)
        ring(base,roof,colour,layer);m.face(roof,top,RENDER,layer)
    def spar(p,q,width,colour=METAL,lod=CLOSE):
        beam(m,p,q,width,colour,lod=lod)
    # An inset well, padded cockpit coamings and a dark tiller well.
    coaming=height+.026
    front=.245 if openboat else -.11 if sloop else -.066
    box(-.432,front,.315,height*.89,coaming,0,white,(70,81,82))
    for side in (-1,1):
        box(-.425,front,.047,coaming-.021,coaming+.087,side*.284,white,
            TEAK if noise(32)>.54 else white,CLOSE)
    if openboat:
        for a in (-.36,.07):
            box(a,a+.081,.267,coaming+.03,coaming+.146,0,TEAK,white,CLOSE)
        engine=(52,59,66)
        box(-.526,-.446,.098,.146,coaming+.264,0,engine,engine)
        box(.186,.28,.23,height*.95,coaming+.284,0,cloth,cloth,CLOSE,.036)
    else:
        # Taper the forward end. A single folded strip of smoked glass
        # sits between the deckhouse and its slightly projecting roof.
        if sloop:a,b,w=-.149,.269,.301
        elif fishing:a,b,w=-.071,.243,.345
        else:a,b,w=-.102,.248,.348
        level=height+.18
        ceiling=height+(.504 if sloop else 1.146 if fishing else .967)
        glass=(56,79,89)
        box(a,b,w,height*.79,level,0,white,white)
        box(a+.009,b-.009,w-.012,level,ceiling-.108,0,glass,glass,inset=.042)
        box(a+.036,b-.036,w-.033,ceiling-.108,ceiling,0,white,white)
        for side in (-1.,1.):
            for t in (.14,.51,.79):
                v0=(1.-t)*(a+.009)+t*(b-.009)
                v1=(1.-t)*(a+.051)+t*(b-.051)
                spar(P(v0,(w-.011)*side,level),P(v1,(w-.053)*side,ceiling-.08),.079,white)
        if sloop:
            # Tied up with the sails furled. The deck is visible from
            # above at soaring height, the rig from a low coastal pass.
            station=.081+.044*noise(6)
            top=ceiling+L*(1.047+.229*noise(1));goose=ceiling+.911
            mast=P(station,0,top)
            spar(P(station,0,ceiling-.15),mast,.119,METAL,LOCAL)
            spar(P(-.371,0,goose+.071),P(station,0,goose),.186,cloth,LOCAL)
            spar(P(-.377,0,goose-.031),P(station,0,goose-.096),.068)
            # Spreaders, shrouds, forestay and furled headsail.
            shelf=goose+(top-goose)*.446
            spar(P(station,-.392,shelf),P(station,.392,shelf),.073)
            spar(P(.47,0,rim(.47)),P(station,0,top-.492),.061,tone(white,.83))
            for side in [-1.,1.]:
                stay=P(station,.373*side,shelf)
                spar(P(station-.061,.426*side,height*.969),stay,.037,(79,82,84))
                spar(stay,P(station,0,top-.77),.036,(83,86,89))
            m.mask(*mast[:2],A,.185,.185,H+height,H+top,SOLID)
            # Companionway hatch and contrasting washboards.
            box(-.116,-.032,.139,ceiling-.04,ceiling+.075,0,METAL,TEAK,CLOSE)
            box(.151,.218,.097,ceiling-.04,ceiling+.072,0,METAL,glass,CLOSE)
        elif fishing:
            box(.002,.117,.112,ceiling,ceiling+.112,0,cloth,cloth,CLOSE)
            spar(P(.052,0,ceiling),P(.052,0,ceiling+1.512),.097)
            spar(P(.052,-.201,ceiling+1.227),P(.052,.201,ceiling+1.227),.082,white)
            for i in range(3):
                box(-.31,-.225,.069,coaming,coaming+.284,.151*(i-1),TEAK,dye,CLOSE)
        else:
            box(-.373,-.167,.24,coaming-.01,coaming+.277,0,white,cloth,CLOSE,.026)
            for side in [-1.,1.]:
                spar(P(-.097,side*.285,ceiling-.104),P(-.173,side*.255,ceiling+.336),.101,white)
            spar(P(-.173,-.255,ceiling+.336),P(-.173,.255,ceiling+.336),.099,white)
    # Hull collision spans the principal body, inside the bow and stern.
    centre=P(-.054,0,0)
    m.mask(*centre[:2],A,L*.805,W*.853,H-.28,H+(height+.14 if openboat else ceiling),SOLID)
    return role
