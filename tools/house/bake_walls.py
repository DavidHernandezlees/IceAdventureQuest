"""Bake the seven empty rooms with a level camera and shifted lens.
Run with Blender 4.3+ from the project root, passing -- build-house/front [optional room IDs].
All movable pieces and their shadows are placed by the game.
"""
import bpy
import json
import random
import sys
from math import pi, cos, sin
from mathutils import Vector
from pathlib import Path

root = Path(__file__).resolve().parents[2]
catalog = json.loads((root/"content/house.json").read_text())
args=sys.argv[sys.argv.index("--")+1:]
output = Path(args[0]).resolve()
output.mkdir(exist_ok=True)

def color(hexcode):
    return tuple((int(hexcode[i:i+2],16)/255)**2.2 for i in (0,2,4))+(1,)

def material(c, grain=None, light=0, metallic=0):
    mat=bpy.data.materials.new(c)
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    p=nodes["Principled BSDF"]
    p.inputs['Base Color'].default_value=color(c)
    p.inputs['Roughness'].default_value=.66
    p.inputs['Metallic'].default_value=metallic
    if light:
        p.inputs["Emission Color"].default_value=color(c)
        p.inputs["Emission Strength"].default_value=light
    if grain:
        tex=nodes.new("ShaderNodeTexCoord")
        vec=nodes.new("ShaderNodeVectorMath")
        vec.operation='MULTIPLY'
        vec.inputs[1].default_value=grain
        noise=nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value=5
        noise.inputs["Detail"].default_value=4
        ramp=nodes.new("ShaderNodeValToRGB")
        for stop,factor in zip(ramp.color_ramp.elements,(.42,1.38)):
            stop.color=tuple(min(1,v*factor) for v in color(c)[:3])+(1,)
        link(tex.outputs["Object"],vec.inputs[0])
        link(vec.outputs[0],noise.inputs[0])
        link(noise.outputs[0],ramp.inputs[0])
        link(ramp.outputs[0],p.inputs["Base Color"])
    return mat

def solid(points,faces,m):
    mesh=bpy.data.meshes.new('Surface')
    mesh.from_pydata(points,[],faces)
    mesh.materials.append(m)
    o=bpy.data.objects.new("Detail",mesh)
    bpy.context.scene.collection.objects.link(o)
    return o

def box(x,y,z,w,d,h,m,b=.004):
    o=solid([(i*w/2,j*d/2,k*h/2) for k in (-1,1) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],
        [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],m)
    o.location=(x,y,z)
    if b:
        mod=o.modifiers.new("Eased edge","BEVEL")
        mod.width=min(b,w*.45,d*.45,h*.45)
        mod.segments=3
        mod.harden_normals=True
    return o

def lathe(x,y,z,profile,mat):
    n=48
    pts=[(x+r*cos(2*pi*j/n),y+r*sin(2*pi*j/n),z+h) for r,h in profile for j in range(n)]
    quads=[(i*n+j,i*n+(j+1)%n,(i+1)*n+(j+1)%n,(i+1)*n+j)
           for i in range(len(profile)-1) for j in range(n)]
    obj=solid(pts,quads,mat)
    for p in obj.data.polygons:
        p.use_smooth=True

def light(x,y,z,aim,strength,size,tint,span=None):
    data=bpy.data.lights.new("Light","AREA")
    data.energy=strength
    data.size=size
    data.color=tint
    if span:
        data.shape="RECTANGLE"
        data.size_y=span
    obj=bpy.data.objects.new("Light",data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location=(x,y,z)
    obj.rotation_euler=(Vector(aim)-obj.location).to_track_quat('-Z','Y').to_euler()

def render(room):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    idx=room["id"]
    rng=random.Random(83+idx)
    layout=room["layout"]
    width,depth=room["width"],room["depth"]
    W,Y=width/2,depth/2
    H=3.16
    # These are also the constants in FrontProjection in RoomProjection.h.
    # Extend the physical room around the original 1536 x 1280 camera gate.
    # The game maps this square texture to 3072 x 4096.
    scene.render.resolution_x,scene.render.resolution_y=2048,2048
    scene.render.pixel_aspect_x=3
    scene.render.pixel_aspect_y=4
    scene.render.resolution_percentage=100
    camera=bpy.data.cameras.new("Front")
    camera.sensor_fit='HORIZONTAL'
    camera.lens=camera.sensor_width*.143*(depth+.50)*1280/3072
    camera.shift_y=(358.4-.735*1280)/3072
    eye=bpy.data.objects.new("Front",camera)
    scene.collection.objects.link(eye)
    eye.location=(0,-Y-.5,2.25)
    eye.rotation_euler=(pi/2,0,0)
    scene.camera=eye
    scene.world=bpy.data.worlds.new("Overcast sky")
    scene.world.color=(.76,.83,.94)
    scene.render.engine="CYCLES"
    scene.cycles.samples=12
    scene.cycles.use_adaptive_sampling=True
    scene.cycles.adaptive_min_samples=4
    scene.cycles.adaptive_threshold=.05
    scene.cycles.max_bounces=3
    scene.cycles.use_denoising=True
    scene.cycles.denoiser="OPENIMAGEDENOISE"
    scene.cycles.sample_clamp_indirect=2.5
    scene.view_settings.look="AgX - Medium High Contrast"
    plaster=material(["f2e5ce","f4ebdf","e8e2d1","c4c5ac","ded1b7","f5efe7","eadfcb"][idx],(10,10,10))
    cream=material("fdf3e4")
    oak=material("ba8860",(16,14,.68))
    brown=material("78422b",(16,14,.77))
    timber=brown if idx in (3,4,6) else oak
    ivory=material("eee3d2",(14,8,1))
    dark=material("302820")
    gold=material("d9a04d",metallic=.75)
    pearl=material("fff2cb",light=2.9)
    led=material("ffcd77",light=4.2)
    olive=material("78836d",(8,12,1.1))
    stone=material("ede2d1",(1,2,.5))
    flooring=material("ffffff")
    tree=flooring.node_tree
    im=tree.nodes.new("ShaderNodeTexImage")
    im.image=bpy.data.images.load(str(root/"Resources/interior/portrait"/("stone.webp" if idx in (2,5) else "oak.webp")))
    tree.links.new(tree.nodes.new("ShaderNodeTexCoord").outputs["Generated"],im.inputs["Vector"])
    mix=tree.nodes.new("ShaderNodeMixRGB")
    mix.blend_type='MULTIPLY'
    mix.inputs[0].default_value=1
    mix.inputs[2].default_value=color("b9886d" if idx in (3,4) else "fbf6ee")
    tree.links.new(im.outputs[0],mix.inputs[1])
    tree.links.new(mix.outputs[0],tree.nodes["Principled BSDF"].inputs["Base Color"])
    box(0,0,-.05,width,depth,.1,flooring,0)
    if idx in (2,5):
        grout=material("bcb4a6")
        for j in range(-4,5):
            if abs(j)<Y: box(0,j,.0001,width,.006,.0002,grout,0)
            if abs(j)<W: box(j,0,.0001,.006,depth,.0002,grout,0)
    box(0,0,H+.05,width,depth,.1,cream)
    for side in (-1,1):
        box(side*(W-.52),0,H-.014,.028,depth,.028,timber)
        box(side*(W-.56),0,H-.012,.021,depth,.026,led)
    for dy in (.75,.79):
        box(0,-Y+dy,H-.012,width-1.08,.014,.024,timber)
    for x in (-.57,.57):
        lathe(x,-Y+1.03,H-.03,[(0,0),(.057,0),(.065,.02),(0,.025)],gold)
        lathe(x,-Y+1.03,H-.033,[(0,0),(.044,0),(.044,.01),(0,.01)],pearl)
    box(0,Y+.06,H/2,width,.12,H,plaster)
    box(0,Y-.03,.063,width,.06,.126,timber)
    for sign in (-1,1):
        box(sign*(W+.06),0,H/2,.12,depth,H,plaster)
        box(sign*(W-.03),0,.063,.06,depth,.126,timber)
        box(sign*(W-.12),0,H-.06,.24,depth,.12,cream)
        box(sign*(W-.246),0,H-.09,.018,depth,.025,led)
    box(0,Y-.13,H-.06,width,.26,.12,cream)
    box(0,Y-.263,H-.09,width,.015,.025,led)
    light(0,Y-.325,H-.13,(0,Y,H-1),54,width*.92,(1,.70,.43),.09)
    for side,at in layout["windows"]:
        s=1 if side==1 else -1
        if side in (1,3):
            for sign in (-1,1):
                box(s*(W-.079),at+sign*1.15,1.62,.084,.08,2.34,dark)
                for j in range(11):
                    box(s*(W-.21-.048*cos(j*1.5)),at+sign*(.804+j*.053),1.51,.10,.077,2.91,ivory,.035)
            box(s*(W-.065),at,1.62,.03,2.3,2.38,material("d8ecff",light=1.56))
            box(s*(W-.12),at,.42,.26,2.45,.068,timber)
            box(s*(W-.10),at,1.62,.05,.038,2.39,dark)
            light(s*(W-.22),at,1.90,(0,.9,.68),215,1.67,(1,.91,.77),2.32)
        if side==0:
            # Layered alpine landscape beyond the window.
            box(at,Y-.06,1.80,2.42,.02,2.07,material("b1d3ec",light=1.20))
            for i,tone in enumerate(["bfd4dc","91acb4","577878","2a5145"]):
                pts=[(at-1.21,Y-.08-i*.005,.77),(at+1.21,Y-.08-i*.005,.77)]
                for j in range(81):
                    x=1.21-j*.03025
                    z=2.16-.245*i+.12*sin(5*x+3*i)+.12*cos(3*x+2*i)+rng.random()*.105
                    pts.append((at+x,Y-.08-i*.005,z))
                solid(pts,[tuple(range(len(pts)))],material(tone,light=.84))
            for x in [-1.185,-.388,.388,1.185]:
                box(at+x,Y-.13,1.80,.048,.054,2.12,dark)
            for z in (.77,2.84):
                box(at,Y-.13,z,2.41,.069,.062,dark)
            box(at,Y-.17,.73,2.62,.34,.072,timber)
            for sign in (-1,1):
                for j in range(10):
                    box(at+sign*(1.08+j*.048),Y-.215-.04*cos(j*1.7),1.56,.069,.081,2.98,ivory,.025)
    for side,at in layout["doors"]+layout["entrances"]:
        if side==2:continue
        def panel(u,inset,z,w,d,h,mat):
            if side==0: return box(at+u,Y-inset,z,w,d,h,mat)
            return box((1 if side==1 else -1)*(W-inset),at+u,z,d,w,h,mat)
        panel(0,.052,1.21,1.15,.061,2.42,dark)
        panel(0,.085,1.18,1.022,.04,2.34,timber)
        for u in (-.55,.55): panel(u,.101,1.20,.068,.086,2.40,timber)
        panel(0,.101,2.38,1.166,.086,.079,timber)
        for u in (-.38,-.354): panel(u,.11,1.17,.009,.02,2.32,dark)
        panel(.384,.136,1.02,.054,.052,.178,dark)
        panel(.34,.169,1.06,.15,.028,.028,gold)
    # Millwork and light fittings are part of the shell.
    if idx in (0,1,4,6):
        for sign in (-1,1):
            for j in range(12 if idx in (0,4) else 9):
                x=sign*(W-.08-j*.058)
                box(x,Y-.049,H*.492,.039,.068,H*.94,timber)
            x=sign*(W-.88)
            box(x,Y-.085,1.875,.084,.092,.66,gold)
            box(x,Y-.14,1.88,.056,.054,.52,pearl)
            light(x,Y-.32,1.88,(x,Y,1.88),6,.36,(1,.71,.4))
    if idx==1:
        box(-.48,Y-.056,.62,width-.96,.094,1.23,timber)
        box(-.48,Y-.117,1.237,width-.96,.05,.02,led)
    if idx==2:
        box(-1.35,Y-.036,1.22,3.62,.06,1.31,stone)
        for n in range(7):
            x=-2.915+.511*n
            box(x,Y-.234,2.25,.503,.44,1.08,olive)
            box(x,Y-.47,1.82,.203,.018,.016,gold)
        box(-1.38,Y-.3,1.706,3.61,.245,.017,led)
        light(-1.35,Y-.32,1.64,(-1.35,Y-.14,1.02),31,3.1,(1,.77,.5),.11)
        box(-.55,Y-.30,1.722,1.33,.592,.142,dark)
        box(-.55,Y-.35,2.26,.746,.45,1.07,timber)
    for x in (-1.13,1.13):
        for y in (Y-1.22,.53,-1.29):
            lathe(x,y,H-.02,[(0,0),(.062,0),(.069,.012),(0,.014)],gold)
            lathe(x,y,H-.026,[(0,0),(.049,0),(.049,.01),(0,.01)],pearl)
    if idx in (0,1,2,4,6):
        xs=[-.72,0,.72] if idx==2 else [-.25,.16,.45] if idx in (0,4) else [-.035]
        for j,x in enumerate(xs):
            if idx==1:x+=.86
            if idx==0:x-=.23
            r=.208 if idx==2 else [.232,.185,.116][j] if idx in (0,4) else .31
            y=.50 if idx==6 else 1.12 if idx==2 else 1.43
            z=(2.38 if idx==2 else 2.52)+(.145*j if idx in (0,4) else 0)
            box(x,y,(H+z)/2,.012,.012,H-z,dark)
            lathe(x,y,z,[(0,.007),(.045,.007),(.048,.112),(0,.112)],gold)
            if idx in (0,4):
                lathe(x,y,z-.134,[(r*sin(i*pi/24),-r*cos(i*pi/24)) for i in range(25)],pearl)
            else:
                lathe(x,y,z,[(0,-.128),(r*.96,-.13),(r,-.102),(r*.76,.012),(.042,.059)],timber)
                lathe(x,y,z,[(0,-.138),(.92*r,-.139),(.94*r,-.125),(0,-.12)],pearl)
    light(-.6,-Y+.21,2.5,(0,Y,1.1),298,width*.58,(1,.92,.85),1.86)
    light(0,1.32,3.065,(0,1.5,.05),118,width*.56,(1,.836,.635),1.33)
    scene.render.image_settings.file_format='WEBP'
    scene.render.image_settings.quality=94
    scene.render.image_settings.color_mode='RGB'
    scene.render.filepath=str(output/("room%d.webp"%idx))
    bpy.ops.render.render(write_still=True)

ids=list(map(int,args[1:])) if len(args)>1 else range(7)
for index in ids:
    render(catalog["rooms"][index])
