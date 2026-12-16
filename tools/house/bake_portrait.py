"""Build the overhead furniture atlas using Blender 4.3+ in background mode.
blender -b --factory-startup -P tools/house/bake_portrait.py
All measurements are metres. IDs 24 through 47 follow the save file order.
"""
import bpy
import math
import random
from math import cos, sin, pi
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
out = ROOT / "Resources/interior/portrait"
out.mkdir(exist_ok=True)
random.seed(131)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 24
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 3
scene.cycles.transparent_max_bounces = 4
scene.render.film_transparent = True
scene.render.resolution_x = 2048
scene.render.resolution_y = 1536
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.world = bpy.data.worlds.new("Daylight")
scene.world.color = (.61, .66, .75)
bpy.ops.object.camera_add(location=(0,0,12))
scene.camera = bpy.context.object
scene.camera.data.type = 'ORTHO'
scene.camera.data.ortho_scale = 4*3.36
bpy.ops.object.light_add(type='SUN', location=(0,0,10),rotation=(.40,-.48,0))
sun=bpy.context.object
sun.data.energy=2.9
sun.data.color=(1,.89,.76)
sun.data.angle=.65

def color(hexcode):
    return tuple((int(hexcode[i:i+2],16)/255.)**2.2 for i in (0,2,4))+(1.,)

def finish(code, kind="cloth"):
    mat=bpy.data.materials.new(kind+" "+code)
    mat.use_nodes=True
    ns=mat.node_tree.nodes
    link=mat.node_tree.links.new
    shader=ns.get("Principled BSDF")
    tint=color(code)
    shader.inputs["Base Color"].default_value=tint
    shader.inputs["Roughness"].default_value=.76 if kind=="cloth" else .37
    if kind=="metal":
        shader.inputs["Metallic"].default_value=.72
    if kind=="light":
        shader.inputs["Emission Color"].default_value=tint
        shader.inputs["Emission Strength"].default_value=3
    if kind in ("wood","stone","cloth"):
        coord=ns.new("ShaderNodeTexCoord")
        n=ns.new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value={"wood":5,"stone":3.6,"cloth":116}[kind]
        n.inputs["Detail"].default_value=4
        mapping=ns.new("ShaderNodeVectorMath")
        mapping.operation='MULTIPLY'
        mapping.inputs[1].default_value={"wood":(.65,14,9),"stone":(1,2,.5),"cloth":(1,1,1)}[kind]
        link(coord.outputs["Object"],mapping.inputs[0])
        link(mapping.outputs[0],n.inputs[0])
        ramp=ns.new("ShaderNodeValToRGB")
        stops=ramp.color_ramp.elements
        stops[0].position=.32 if kind!="stone" else .4
        stops[1].position=.69 if kind!="stone" else .45
        stops[0].color=tuple(v*(.85 if kind=="cloth" else .68) for v in tint[:3])+(1,)
        stops[1].color=tuple(v*(1.10 if kind=="cloth" else 1.18) for v in tint[:3])+(1,)
        link(n.outputs[0],ramp.inputs[0])
        link(ramp.outputs[0],shader.inputs["Base Color"])
        bump=ns.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value=.16
        bump.inputs["Distance"].default_value=.009 if kind=="cloth" else .002
        link(n.outputs[0],bump.inputs['Height'])
        link(bump.outputs[0],shader.inputs['Normal'])
    return mat

oak=finish("bc8f62","wood")
walnut=finish("71452f","wood")
teak=finish("99613b","wood")
linen=finish("eee3cd")
white=finish("fffdf5")
clay=finish("b36340")
sand=finish("cfb492")
forest=finish("374c3d")
sage=finish("859079")
slate=finish("454545")
brass=finish("e8ad57","metal")
steel=finish("a3abb2","metal")
onyx=finish("20262a","ceramic")
ceramic=finish("fcf6eb","ceramic")
porcelain=finish("d4c7b6","ceramic")
stone=finish("f3ecdf","stone")
basalt=finish("484340","stone")
glow=finish("ffcb75","light")
pool=finish("9bccca","ceramic")
leaf=[finish(c,"plant") for c in ("1c442a","547535","384f22","779140","264a28","79995b")]
books=[clay,slate,forest,linen,sand,white,teak]
def obj(o,mat,angle=0):
    o.data.materials.append(mat)
    o.rotation_euler.z=angle
    o.parent=group
    return o

def box(x,y,z,w,d,h,mat,b=.012,rot=0):
    mesh=bpy.data.meshes.new("Joinery")
    mesh.from_pydata([(i*w/2,j*d/2,k*h/2) for k in (-1,1)
                      for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],[],
                     [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)])
    o=obj(bpy.data.objects.new("Joinery",mesh),mat,rot)
    scene.collection.objects.link(o)
    o.location=(x,y,z)
    if b:
        mod=o.modifiers.new("Soft edges",'BEVEL')
        mod.width=min(b,.495*min(w,d,h))
        mod.segments=5
        mod.harden_normals=True
        o.modifiers.new("Weighted corners",'WEIGHTED_NORMAL')
    return o

def oval(x,y,z,w,d,h,mat,roundtop=False):
    if roundtop:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=32,ring_count=14,location=(x,y,z))
    else:
        bpy.ops.mesh.primitive_cylinder_add(vertices=64,depth=2,location=(x,y,z))
    o=obj(bpy.context.object,mat)
    o.scale=(w/2,d/2,h/2)
    for p in o.data.polygons:p.use_smooth=roundtop or len(p.vertices)==4
    if not roundtop:
        mod=o.modifiers.new("Lip",'BEVEL')
        mod.width=.055
        mod.segments=3
    return o

def line(points,r,mat):
    c=bpy.data.curves.new("Piping","CURVE")
    c.dimensions='3D'
    c.bevel_depth=r
    c.bevel_resolution=2
    spline=c.splines.new("POLY")
    spline.points.add(len(points)-1)
    for pt,xyz in zip(spline.points,points):pt.co=(*xyz,1.)
    o=bpy.data.objects.new("Detail",c)
    scene.collection.objects.link(o)
    return obj(o,mat)

def pillow(x,y,z,w,d,mat,rot=0,h=.24):
    base=box(x,y,z,w,d,h,mat,h*.48,rot)
    m=base.modifiers.new("Soft fill","SUBSURF")
    m.levels=m.render_levels=2
    oval(x,y,z+.045,w*.94,d*.96,h*.95,mat,True).rotation_euler.z=rot
    pts=[]
    for i in range(65):
        a=i*pi/32
        u=math.copysign(abs(cos(a))**.27,cos(a))*w*.492
        v=math.copysign(abs(sin(a))**.27,sin(a))*d*.492
        pts.append((x+u*cos(rot)-v*sin(rot),y+v*cos(rot)+u*sin(rot),z+.019))
    line(pts,.007,mat)

def foliage(x,y,z,s):
    oval(x,y,z+.105*s,.46*s,.46*s,.21*s,porcelain)
    oval(x,y,z+.216*s,.408*s,.408*s,.023*s,walnut)
    for i in range(42):
        a=2.4*i
        radius=s*(.41-i*.006)*random.uniform(.73,1.0)
        h=s*(.48+i*.011)
        tip=(x+radius*cos(a),y+radius*sin(a),z+h)
        pts=[]
        for j in range(8):
            t=j/7
            u=radius*t
            v=.069*sin(t*pi)**.65*s
            for k in [-1,0,1]:
                pts.append((x+u*cos(a)-v*k*sin(a), y+u*sin(a)+v*k*cos(a),
                            z+h-.18*s*(1-t)**2+.07*s*sin(pi*t)-abs(k)*v*.44))
        mesh=bpy.data.meshes.new("Foliage")
        mesh.from_pydata(pts,[],[(j,j+1,j+4,j+3) for j in range(20) if j%3!=2])
        o=bpy.data.objects.new("Leaf",mesh)
        scene.collection.objects.link(o)
        obj(o,random.choice(leaf))
        line([(x,y,z+.22*s)]+pts[1::3],.0025*s,leaf[-1])

def stack(x,y,z):
    for i,m in enumerate((slate,white,clay)):
        box(x,y,z+.024+i*.047,.27,.2,.046,m,.004,.14*i)
    box(x,y,z+.143,.136,.084,.005,linen,.001,.28)
    for i in [-1,0,1]:box(x,y+i*.016,z+.147,.09,.006,.003,walnut,0,.28)

def candle(x,y,z,s=1):
    oval(x,y,z+.05*s,.109*s,.109*s,.10*s,brass)
    oval(x,y,z+.103*s,.092*s,.092*s,.012*s,white)
    oval(x,y,z+.118*s,.025*s,.025*s,.029*s,glow,True)

def tap(x,y,z):
    line([(x,y,z),(x,y,z+.23),(x,y-.14,z+.26),(x,y-.17,z+.17)],.016,brass)
    oval(x,y,z+.015,.077,.077,.03,brass)

def tableware(x,y,z):
    for w,m in ((.30,ceramic),(.256,porcelain),(.229,white)):
        z+=.016
        oval(x,y,z,w,w,.02,m)
    box(x-.04,y,z+.044,.094,.215,.048,sage,.016,-.22)
    box(x-.04,y,z+.075,.122,.024,.013,brass,.004,-.22)

def cushion(x,y,z,w,h,fabric,angle=0):
    # A pinched seam around a bulging upholstered face.
    verts,faces=[],[]
    rows,cols=24,64
    def signed(a,e):
        return math.copysign(abs(a)**e,a)
    for j in range(rows+1):
        phi=(j/rows-.5)*pi
        r=cos(phi)**.50
        for i in range(cols):
            a=2*pi*i/cols
            u=w*.5*r*signed(cos(a),.46)
            v=h*.5*r*signed(sin(a),.46)
            depth=.123*signed(sin(phi),.77)
            verts.append((u*cos(angle)-v*sin(angle),depth+.28*v,u*sin(angle)+v*cos(angle)))
            if j<rows:
                a0=j*cols+i
                b0=j*cols+(i+1)%cols
                faces.append((a0,b0,b0+cols,a0+cols))
    mesh=bpy.data.meshes.new("Cushion")
    mesh.from_pydata(verts,[],faces)
    o=obj(bpy.data.objects.new("Cushion",mesh),fabric)
    scene.collection.objects.link(o)
    o.location=(x,y,z)
    for face in mesh.polygons: face.use_smooth=True
    band=verts[rows//2*cols:(rows//2+1)*cols]
    line([(x+u,y+d,z+v) for u,d,v in band+band[:1]],.007,fabric)

def runner():
    # Continuous folds over the foot and both sides of the bed.
    verts,faces=[],[]
    rows,cols=40,156
    for j in range(rows+1):
        t=j/rows
        for i in range(cols+1):
            u=(i/cols-.5)*2.50
            a=max(0,abs(u)-.926)
            x=math.copysign(min(abs(u),.926)+.09*sin(min(pi/2,a/.09)),u)
            drop=.09*(1-cos(min(pi/2,a/.09)))+max(0,a-.09*pi/2)
            y=-1.05+.73*t+.013*cos(9*u)
            z=.837-drop+.013*sin(24*u+2*t)+.009*cos(39*u-1.7*t)+.018*cos(pi*t)
            verts.append((x,y,z))
            if i<cols and j<rows:
                q=j*(cols+1)+i
                faces.append((q,q+1,q+cols+2,q+cols+1))
    mesh=bpy.data.meshes.new("Throw")
    mesh.from_pydata(verts,[],faces)
    o=obj(bpy.data.objects.new("Throw",mesh),sage)
    scene.collection.objects.link(o)
    mesh.materials.append(linen)
    for f in mesh.polygons:
        f.use_smooth=True
        if f.index//cols in (2,4,5,34,35,37): f.material_index=1
    o.modifiers.new("Folded edge","SOLIDIFY").thickness=.025
    for x,y,z in verts[:cols+1:2]:
        line([(x,y,z),(x,y-.041,z-.025),(x+.007,y-.052,z-.095+.013*sin(21*x))],.005,linen)

def make(k):
    if k in (0,1):
        w=2.55 if k==0 else 1.09
        fabric=linen if k==0 else sage
        box(0,0,.235,w,1.03,.35,fabric,.17)
        for i in (-1,1):
            box(i*(w/2-.104),0,.46,.205,1.025,.465,fabric,.1)
        box(0,.38,.56,w,.27,.78,fabric,.13)
        n=3 if k==0 else 1
        u=(w-.4)/n
        for i in range(n):
            x=u*(i-(n-1)*.5)
            pillow(x,-.117,.43,u-.007,.78,fabric)
            cushion(x,.188,.76,u-.012,.485,fabric)
        if k==0:
            cushion(-.827,-.016,.735,.413,.40,sage,.18)
            cushion(-.54,-.086,.703,.37,.32,sand,-.12)
            cushion(.825,-.04,.74,.418,.418,clay,-.21)
            for i in range(18):
                x=.212+i*.024
                box(x,-.228,.633+.011*sin(i*2),.045,.56,.045,sand,.018,.07)
        else:cushion(.03,-.005,.732,.48,.33,linen,.16)
    elif k==2:
        box(0,0,.019,2.64,1.83,.03,sand,0)
        box(0,0,.036,2.59,1.775,.012,linen,0)
        for i in (-1,1):
            for j in range(68):box(1.34*i,(j-33.5)*.026,.026,.085,.014,.018,linen,0)
            for j in range(3):
                box(0,i*(.84-j*.035),.045,2.5-j*.07,.01,.006,sand,0)
                box(i*(1.25-j*.035),0,.045,.01,1.68-j*.07,.006,sand,0)
        for j in range(11):
            x=(j-5)*.2
            line([(x+.094*sin(i*pi/2),.178*i-.71,.046) for i in range(9)],.005,sand)
    elif k==3:
        oval(0,0,.212,.89,.54,.382,walnut)
        oval(0,0,.42,1.43,.86,.078,stone)
        stack(-.29,.04,.46)
        oval(.25,0,.484,.48,.48,.048,teak)
        foliage(.25,.04,.51,.45)
        candle(.1,-.104,.51)
    elif k in (4,7):
        w=.54 if k==4 else .31
        if k==7:box(0,0,.29,.62,.48,.57,oak,.029)
        z=1.55 if k==4 else .92
        base=0 if k==4 else .575
        oval(0,0,base+.024,.79*w,.79*w,.048,teak)
        oval(0,0,(z+base)/2,.04,.04,z-base,brass)
        oval(0,0,z,w,w,.27,linen)
        oval(0,0,z+.14,w*.93,w*.93,.024,glow)
        oval(0,0,z+.16,.08,.08,.022,brass)
        if k==7:candle(-.215,-.115,.588)
    elif k==5:foliage(0,0,0,1.08)
    elif k==6:
        box(0,0,.125,1.83,2.03,.22,walnut,.048)
        box(0,0,.279,2.028,2.174,.23,teak,.054)
        box(0,0,.353,2.034,2.18,.021,brass,.007)
        box(0,.983,.69,2.032,.195,1.36,walnut,.072)
        for j in range(7):
            box((j-3)*.284,.889,.877,.282,.141,.928,sand,.063)
        box(0,-.049,.508,1.976,2.029,.305,white,.13)
        box(0,-.329,.68,2.008,1.47,.244,linen,.11)
        box(0,.308,.78,2,.245,.139,white,.07)
        for i in (-1,1):
            cushion(.466*i,.669,.961,.905,.538,white,.036*i)
            cushion(.395*i,.405,.928,.736,.412,sand,-.047*i)
        cushion(0,.178,.913,.63,.297,forest)
        runner()
    elif k in (8,20):
        w,d=(1.72,.64) if k==8 else (1.60,.42)
        box(0,0,.73,w,d,1.46,walnut)
        for i in (-1,0,1):box(i*(w/2-.025),0,1.74,.047,d,.61,oak)
        for i in (-1,1):box(0,i*(d/2-.018),1.75,w,.042,.61,oak)
        for i in range(22):
            x=(i-10.5)*w/23
            fabric=random.choice(books)
            if k==8:
                box(x,0,1.72,.071,.51,.51,fabric,.031,.06*sin(i))
                line([(x,-.217,1.979),(x+.006,0,2.035),(x,.217,1.979)],.009,teak)
            else:
                box(x,0,1.67,.063,d*.82,random.uniform(.32,.62),fabric,.01)
        if k==8:box(0,.035,2.052,w-.04,.022,.028,brass)
        else:
            box(.388,0,2.045,.641,.38,.027,teak)
            foliage(.4,0,2.06,.46)
    elif k in (9,10,23):
        w,d,h=[(1.84,.49,.78),(2.32,.53,.53),(2.18,.60,1.21)][(9,10,23).index(k)]
        box(0,0,h/2,w,d,h,walnut if k!=23 else stone,.024)
        if k==10:
            box(0,.012,h+.53,1.97,.082,1.047,onyx,.016)
            box(0,-.045,h+.91,1.87,.029,.051,steel)
            box(0,-.178,h+.036,1.34,.09,.064,slate)
        else:
            stack(-.496,.022,h)
            foliage(.56,0,h,.56)
            candle(.16,.02,h)
            if k==23:
                box(0,-.213,h+.012,1.77,.134,.022,onyx)
                for i in range(18):oval((i-8.5)*.09,-.211,h+.026,.07,.048,.052,glow,True)
    elif k in (11,12,13,16):
        w,d=[(2.38,1.03),(2.29,.8),(1.95,.76),(1.62,.65)][(11,12,13,16).index(k)]
        box(0,0,.444,w-.042,d-.048,.886,sage,.023)
        box(0,0,.926,w,d,.08,stone,.02)
        if k==11:
            oval(-.38,.06,1,.49,.49,.124,walnut)
            for i in range(7):
                oval(-.38+cos(i*2.4)*.142,.06+sin(i*2.4)*.142,1.09,.146,.135,.139,[clay,sage,brass][i%3],True)
            foliage(.746,.153,.97,.72)
            stack(.308,.15,.97)
        if k==12:
            box(-.05,0,.976,1.031,.615,.03,onyx)
            for i in (-1,1):
                for j in (-1,1):
                    for size,z,mat in [(.258,1.,steel),(.237,1.006,basalt),(.172,1.012,steel),(.15,1.019,onyx)]:
                        oval(i*.266-.05,j*.145,z,size,size,.009,mat)
            for i in range(4):oval(.398,.142-i*.088,1.01,.05,.05,.04,steel)
            box(.819,.048,1,.405,.462,.052,oak,.023,-.22)
            foliage(-.864,.092,.97,.563)
        if k==13:
            for w0,d0,z,mat in [(.988,.539,.978,steel),(.911,.455,.989,basalt),(.812,.378,.996,slate)]:
                box(-.15,-.034,z,w0,d0,.018,mat,.009)
            for i in range(8):box(.397+i*.051,-.014,.981,.014,.414,.022,steel)
            oval(-.164,0,1.013,.08,.08,.022,steel)
            tap(-.15,.274,1)
            foliage(-.775,.094,1,.45)
        if k==16:
            for x in [-.365,.365]:
                oval(x,-.042,1.032,.61,.404,.145,ceramic)
                oval(x,-.042,1.109,.51,.32,.016,porcelain)
                oval(x,-.042,1.124,.058,.058,.018,brass)
                tap(x,.191,1.021)
    elif k==14:
        box(0,.025,.99,.963,.77,1.98,steel,.034)
        for i in (-1,1):
            box(.242*i,-.334,1,.47,.114,2,slate,.023)
            box(.073*i,-.409,1.16,.034,.03,.9,steel)
    elif k==15:
        for w,d,z,m in [(1.9,.95,.57,ceramic),(1.74,.795,.609,porcelain),(1.668,.728,.625,pool)]:
            oval(0,0,z/2,w,d,z,m)
        tap(.48,.337,.59)
        for i in range(6):box(-.44+i*.043,0,.662,.039,.815,.056,teak,.007)
        candle(-.37,-.11,.69)
        candle(-.32,.105,.69,.78)
    elif k==17:
        box(0,.29,.426,.459,.2,.853,white,.064)
        oval(0,.295,.859,.08,.056,.014,steel)
        oval(0,-.092,.209,.465,.6,.418,ceramic)
        oval(0,-.11,.424,.38,.481,.025,porcelain)
        oval(0,-.12,.445,.279,.338,.025,pool)
    elif k==18:
        oval(0,0,.412,1.28,.624,.72,walnut)
        oval(0,0,.768,2.17,1.067,.095,teak)
        for i in (-1,1):
            for j in (-1,1):
                tableware(i*.397,j*.30,.817)
                for sign in (-1,1):
                    box(i*.397+sign*.168,j*.291,.83,.016,.192,.014,brass)
            tableware(i*.841,0,.817)
            candle(i*.269,0,.822,.83)
        foliage(0,0,.824,.54)
    elif k==19:
        for i in (-1,1):
            for j in (-1,1):
                oval(i*.154,j*.15,.2,.042,.042,.4,walnut)
        oval(0,0,.44,.561,.55,.153,linen)
        for i in range(27):
            a=(i-13)*.080
            box(.264*sin(a),.246*cos(a),.644,.052,.054,.423,oak,.022,-a)
    elif k==21:
        for x in (-.744,.744):
            box(x,0,.36,.057,.65,.72,teak)
        box(0,0,.759,1.811,.794,.078,walnut)
        box(0,.048,.81,1.017,.579,.019,forest,.009)
        box(0,.148,.846,.62,.419,.058,steel)
        box(0,.183,.882,.559,.19,.019,onyx)
        box(0,.325,1.037,.615,.028,.399,slate,.012,-.004).rotation_euler.x=-.24
        box(0,.011,.882,.194,.093,.009,porcelain)
        box(.636,-.028,.829,.22,.321,.048,linen,.009,.16)
        box(.711,-.034,.873,.014,.29,.015,brass,.004,.16)
        foliage(-.677,.129,.799,.52)
        candle(-.694,-.161,.8)
    elif k==22:
        box(0,0,.504,1.625,.108,1.,walnut)
        box(0,-.026,1.009,1.525,.038,.02,brass)
    else: raise ValueError(k)

for k in range(24):
    group=bpy.data.objects.new("Furniture %d"%(24+k),None)
    scene.collection.objects.link(group)
    group.location=(((k%4)-1.5)*3.36,(2.5-k//4)*3.36,0)
    make(k)

def build_house(placements, destination):
    """Build an editable scene for the seven rectangular rooms in the shipping catalog."""
    global group
    import csv
    import json

    house = json.loads((ROOT / 'content/house.json').read_text())
    words = json.loads((ROOT / 'Resources/text/en.json').read_text())
    prototypes = {}
    for n in range(24,48):
        root = bpy.data.objects["Furniture %d" % n]
        root.location = (0,0,0)
        coll = bpy.data.collections.new(words[house["furniture"][n]["name"]])
        for part in [root] + list(root.children):
            scene.collection.objects.unlink(part)
            coll.objects.link(part)
        prototypes[n] = coll

    def flooring(name, tint):
        mat = finish(tint,"floor")
        tree = mat.node_tree
        im = tree.nodes.new("ShaderNodeTexImage")
        im.image = bpy.data.images.load(str(out / name), check_existing=True)
        tree.links.new(tree.nodes.new("ShaderNodeTexCoord").outputs["Generated"], im.inputs["Vector"])
        mix = tree.nodes.new("ShaderNodeMixRGB")
        mix.blend_type = "MULTIPLY"
        mix.inputs[0].default_value = 1
        mix.inputs[2].default_value = color(tint)
        tree.links.new(im.outputs[0], mix.inputs[1])
        tree.links.new(mix.outputs[0], tree.nodes["Principled BSDF"].inputs["Base Color"])
        return mat

    floors = [flooring("oak.webp","fff8ec"),flooring("oak.webp","ffffff"),
              flooring("oak.webp","aa886e"),flooring("stone.webp","fcf5ed"),
              flooring("stone.webp","e3eadb")]
    glass = finish("badced","glass")
    glass.node_tree.nodes["Principled BSDF"].inputs["Transmission Weight"].default_value=.7
    with open(placements, newline="") as stream:
        items = list(csv.DictReader(stream))
    for room in house["rooms"]:
        w,d = room["width"],room["depth"]
        layout = room["layout"]
        group = bpy.data.objects.new(words[room["name"]], None)
        group.location = (*layout["center"],0)
        scene.collection.objects.link(group)
        box(0,0,-.065,w,d,.13,floors[room["theme"]],.004)
        # Half walls meet at each party line. Each side has its own trim.
        for side in range(4):
            length = d if side%2 else w
            def wall(u,z,width,depth,height,mat,offset=.05,angle=0):
                if width<=.001:
                    return
                if side%2:
                    return box((1 if side==1 else -1)*(w/2-offset),u,z,
                               width,depth,height,mat,.004,pi/2+angle)
                return box(u,(1 if side==0 else -1)*(d/2-offset),z,
                           width,depth,height,mat,.004,angle)
            holes = [(u,1.04,"door") for s,u in layout["doors"]+layout["entrances"] if s==side]
            holes += [(u,2.1,"window") for s,u in layout["windows"] if s==side]
            start = -length/2
            for u,span,kind in sorted(holes)+[(length/2,0,None)]:
                stop = u-span/2
                center = (start+stop)/2
                wall(center,1.31,stop-start,.1,2.62,linen)
                wall(center,2.64,stop-start,.102,.04,slate)
                wall(center,.06,stop-start,.024,.12,oak,.11)
                if kind=="window":
                    wall(u,.39,span,.1,.78,linen)
                    wall(u,.80,span,.16,.04,oak)
                    wall(u,1.61,span,.015,1.58,glass)
                    wall(u,2.42,span,.08,.04,slate)
                    for n in (-3,-1,1,3):
                        wall(u+n*.35,1.61,.035,.06,1.62,slate)
                elif kind=="door":
                    wall(u,.012,span,.1,.024,oak)
                    for sign in (-1,1):
                        wall(u+.5*sign,1.11,.035,.125,2.22,teak)
                    if side in (0,1) or [side,u] in layout["entrances"]:
                        a = math.atan2(.80,.54)
                        wall(u-.21,1.08,.96,.055,2.16,oak,.46,a if side in (1,2) else -a)
                start = u+span/2
        for row in items:
            if int(row["room"])!=room["id"]:
                continue
            model = prototypes[int(row["kind"])]
            item = bpy.data.objects.new(model.name,None)
            scene.collection.objects.link(item)
            item.instance_type = "COLLECTION"
            item.instance_collection = model
            item.parent = group
            item.location = tuple(float(row[key]) for key in ("x","y","z"))
            item.scale = (float(row["scale"]),)*3
            item.rotation_euler.z = -int(row["rotation"])*pi/2
    scene.camera.location = (2.9,-.275,22)
    scene.camera.data.ortho_scale = 21.7
    scene.render.resolution_x,scene.render.resolution_y = 1360,2260
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = '//PetHome.png'
    scene.render.film_transparent = True
    bpy.ops.file.pack_all()
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                area.spaces.active.region_3d.view_perspective='CAMERA'
                area.spaces.active.overlay.show_overlays=False
                area.spaces.active.shading.color_type='MATERIAL'
    bpy.ops.wm.save_as_mainfile(filepath=str(Path(destination).resolve()), compress=True)

import sys
if "--catalog" in sys.argv:
    # Source collections for an isolated front-camera bake without the apartment.
    for k in range(24,48):
        root=bpy.data.objects["Furniture %d"%k]
        root.location=(0,0,0)
        coll=bpy.data.collections.new("Front %d"%k)
        for part in [root]+list(root.children):
            scene.collection.objects.unlink(part)
            coll.objects.link(part)
elif "--house" in sys.argv:
    i = sys.argv.index("--house")
    build_house(sys.argv[i+1],sys.argv[i+2])
else:
    scene.render.image_settings.file_format="WEBP"
    scene.render.image_settings.color_mode="RGBA"
    scene.render.image_settings.quality=94
    # Stay within the 2048 texture limit on older phones.
    for index in range(2):
        scene.camera.location.y = (1.5-3*index)*3.36
        scene.render.filepath = str(out / ("furniture%d.webp" % index))
        bpy.ops.render.render(write_still=True)
