"""Bake the room editor artwork with Blender 4.3 in background mode.
Usage: blender -b -P tools/render_interior.py -- /absolute/output/directory
The ortho scales and origins also define the projection used by InteriorRoom.
"""
import bpy, math, random, sys
from pathlib import Path
from mathutils import Vector
from math import pi, sin, cos
out = Path(sys.argv[sys.argv.index('--') + 1])
out.mkdir(parents=True, exist_ok=True)
rng = random.Random(41)
EYE = Vector((1,-1,1)).normalized()
UP = Vector((-1,1,2)).normalized()
RIGHT = Vector((1,1,0)).normalized()
WORLD_Z = Vector((0,0,1))
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s=bpy.context.scene
    s.render.engine='CYCLES'
    s.cycles.samples=20
    s.cycles.use_denoising=False
    s.render.threads_mode='FIXED'; s.render.threads=6
    s.render.film_transparent=True
    s.render.image_settings.color_mode='RGBA'
    s.render.image_settings.file_format='PNG'
    s.world=bpy.data.worlds.new('Daylight'); s.world.use_nodes=True
    s.world.node_tree.nodes['Background'].inputs[0].default_value=(.80,.87,1,1)
    s.world.node_tree.nodes['Background'].inputs[1].default_value=.78
    s.view_settings.view_transform='Standard'
    return s

def color(h):
    return tuple(((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in (0,2,4))+(1,)
def material(name,h,rough=.52,metal=0,grain=None):
    m=bpy.data.materials.new(name);m.diffuse_color=color(h);m.use_nodes=True
    nt=m.node_tree; shader=nt.nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value=color(h);shader.inputs['Roughness'].default_value=rough
    shader.inputs['Metallic'].default_value=metal
    if grain:
        coord=nt.nodes.new('ShaderNodeTexCoord');vec=nt.nodes.new('ShaderNodeVectorMath')
        vec.operation='MULTIPLY';vec.inputs[1].default_value=grain
        nt.links.new(coord.outputs['Generated'],vec.inputs[0])
        n=nt.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=3
        n.inputs['Detail'].default_value=3
        nt.links.new(vec.outputs[0],n.inputs['Vector'])
        palette=nt.nodes.new('ShaderNodeValToRGB')
        for e,f in zip(palette.color_ramp.elements,[.87,1.09]):e.color=tuple(min(1,x*f) for x in color(h)[:3])+(1,)
        nt.links.new(n.outputs['Fac'],palette.inputs[0]);nt.links.new(palette.outputs[0],shader.inputs['Base Color'])
        bump=nt.nodes.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.15;bump.inputs['Distance'].default_value=.018
        nt.links.new(n.outputs['Fac'],bump.inputs['Height']);nt.links.new(bump.outputs[0],shader.inputs['Normal'])
    return m
def obj(o,m):
    o.data.materials.append(m)
    return o
def box(x,y,z,w,d,h,m,b=.025):
    bpy.ops.mesh.primitive_cube_add(size=1,location=(x,y,z))
    o=bpy.context.object;o.dimensions=(w,d,h)
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if b:
        mod=o.modifiers.new('Rounded edges','BEVEL');mod.width=min(b,min(w,d,h)*.45);mod.segments=3
        o.modifiers.new('Normals','WEIGHTED_NORMAL')
    return obj(o,m)
def ball(x,y,z,rx,ry,rz,m):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10,location=(x,y,z))
    o=bpy.context.object;o.scale=(rx,ry,rz)
    for f in o.data.polygons:f.use_smooth=True
    return obj(o,m)
def cyl(x,y,z,rb,rt,h,m,n=32):
    bpy.ops.mesh.primitive_cone_add(vertices=n,radius1=rb,radius2=rt,depth=h,location=(x,y,z))
    o=bpy.context.object
    for f in o.data.polygons:f.use_smooth=len(f.vertices)==4
    return obj(o,m)
def rod(a,b,r,m):
    a,b=Vector(a),Vector(b);c=(a+b)/2
    o=cyl(*c,r,r,(a-b).length,m,12);o.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler();return o
def legs(w,d,h,m,r=.045):
    for i in (-1,1):
        for j in (-1,1):
            rod((i*w/2,j*d/2,.02),(i*(w/2-.04),j*(d/2-.04),h),r,m)
def books(x,y,z,count):
    for n in range(count):
        h=rng.uniform(.24,.38);w=.066
        box(x+n*.082,y,z+h/2,w,.21,h,[accent,ivory,leaf,wood][n%4],.006)
        box(x+n*.082,y-.109,z+h*.72,w*.76,.008,.016,brass,.001)
def flake(x,y,z,r,m):
    # Embroidered six-point snowflake laid flat on a textile.
    for j in range(6):
        a=j*pi/3; dx,dy=cos(a),sin(a)
        rod((x,y,z),(x+r*dx,y+r*dy,z),r*.052,m)
        for sign in (-1,1):
            b=a+sign*.72
            rod((x+r*.57*dx,y+r*.57*dy,z),
                (x+r*.57*dx+r*.27*cos(b),y+r*.57*dy+r*.27*sin(b),z),r*.035,m)

def penguin(x,y,z,scale):
    def sphere(dx,dy,dz,rx,ry,rz,m):
        return ball(x+scale*dx,y+scale*dy,z+scale*dz,scale*rx,scale*ry,scale*rz,m)
    sphere(0,0,.43,.32,.25,.40,metal);sphere(0,-.16,.40,.246,.14,.31,ivory)
    sphere(0,-.014,.82,.285,.237,.26,metal)
    for i in (-1,1):
        sphere(i*.102,-.211,.84,.096,.045,.101,ivory)
        sphere(i*.102,-.25,.85,.044,.024,.052,metal)
        sphere(i*.099,-.27,.87,.014,.009,.016,ivory)
        sphere(i*.15,-.115,.073,.134,.174,.065,beak)
        wing=sphere(i*.292,0,.46,.085,.12,.24,metal);wing.rotation_euler.y=i*-.26
    sphere(0,-.258,.742,.084,.083,.047,beak)
    sphere(0,0,.65,.253,.238,.070,accent)
    scarf=sphere(.175,-.18,.54,.073,.054,.166,accent);scarf.rotation_euler.y=-.22
    sphere(0,.006,1.018,.216,.188,.102,fabric);sphere(.05,.027,1.126,.066,.066,.066,ivory)

def crystal(x,y,z,height,radius,m,tilt=0):
    base=cyl(x,y,z+height*.38,radius*.70,radius,height*.76,m,6)
    tip=cyl(x,y,z+height*.88,radius,0,height*.24,m,6)
    if tilt:
        for part,t in ((base,.38),(tip,.88)):
            part.location.x+=height*t*sin(tilt);part.rotation_euler.y=tilt

def expedition(k):
    if k==16: # Sled bench with curved runners, slatted seat and a rolled blanket.
        for y in (-.37,.37):
            for a,b in [((-.94,y,.26),(-.79,y,.07)),((-.79,y,.07),(.78,y,.07)),((.78,y,.07),(.98,y,.30))]:
                rod(a,b,.047,brass)
            for x in (-.64,.63):rod((x,y,.08),(x,y,.43),.054,wood)
        for j in range(5):box(0,(j-2)*.16,.45,1.77,.148,.09,wood,.035)
        box(-.15,0,.52,.88,.76,.07,fabric,.03);flake(-.15,0,.56,.23,ivory)
        roll=cyl(.55,.02,.61,.13,.13,.69,accent);roll.rotation_euler.x=pi/2
    elif k==17: # A mushroom night light with a painted wooden stem.
        cyl(0,0,.07,.27,.26,.14,wood);ball(0,0,.44,.18,.17,.38,ivory)
        cap=ball(0,0,.80,.40,.39,.25,fabric)
        for j in range(8):
            a=j*pi/4
            ball(.275*cos(a),.263*sin(a),.956,.067,.063,.037,ivory)
        for x in (-.065,.065):ball(x,-.156,.49,.022,.017,.031,metal)
        smile(0,-.172,.408,.105)
    elif k==18: penguin(0,0,0,1.0)
    elif k==19: # Wrapped chest with a brass clasp and two bow loops.
        box(0,0,.36,1.13,.73,.69,fabric,.09);box(0,0,.71,1.18,.77,.17,accent,.06)
        for x in (-.38,.38):
            box(x,0,.78,.095,.79,.065,ivory,.02);box(x,-.375,.36,.095,.045,.68,ivory)
        box(0,-.405,.62,.17,.05,.19,brass)
        for sign in (-1,1):
            o=ball(sign*.125,0,.88,.19,.076,.067,accent);o.rotation_euler.y=-sign*.38
        ball(0,-.014,.88,.076,.074,.07,ivory)
    elif k==20: # Alpine ski rack.
        box(0,0,.08,1.04,.55,.16,wood);box(0,.12,.76,.98,.10,.12,wood)
        for n,x in enumerate((-.33,-.12,.12,.33)):
            m=fabric if n<2 else accent
            ski=box(x,0,.90,.145,.074,1.68,m,.046);ski.rotation_euler.y=(-.08 if n%2 else .08)
            ball(x+(.06 if n%2==0 else -.06),-.035,1.70,.078,.095,.11,m)
            box(x,-.057,.76,.12,.085,.19,metal)
        for x in (-.47,.48):rod((x,-.13,.08),(x,-.13,1.43),.014,brass);ball(x,-.13,1.44,.028,.033,.066,wood)
    elif k==21: # Cocoa service cart with wheels, thermos and cups.
        for x in (-.48,.48):
            for y in (-.25,.25):
                wh=cyl(x,y,.13,.12,.12,.06,metal);wh.rotation_euler.x=pi/2
                rod((x,y,.19),(x,y,.95),.028,brass)
        for z in (.31,.84):box(0,0,z,1.13,.64,.083,wood)
        box(0,0,.40,.56,.33,.12,fabric);cyl(-.26,.04,1.05,.112,.11,.35,fabric);cyl(-.26,.04,1.25,.11,.094,.07,brass)
        for x in (.12,.34):
            cyl(x,-.075,.95,.071,.093,.15,ivory);cyl(x,-.075,1.028,.078,.078,.005,wood)
    elif k==22: # Snow-tipped evergreen in its carved timber tub.
        cyl(0,0,.20,.24,.32,.40,wood,12);cyl(0,0,.36,.32,.32,.055,brass,12)
        for j,(z,r,h) in enumerate(((.68,.47,.65),(1.01,.39,.63),(1.29,.29,.61))):
            cyl(0,0,z,r,.018,h,leaf,11);cyl(0,0,z+h*.14,r*.73,.012,h*.74,ivory,11)
            for n in range(4):
                a=n*pi/2+j*.72;ball(.73*r*cos(a),.73*r*sin(a),z-h*.22,.046,.046,.05,accent)
    elif k==23: # Stitched play tent on wooden A frames.
        for y in (-.68,.68):
            for x in (-.81,.81):
                rod((x,y,.02),(-x*.11,y,1.48),.045,wood)
        rod((0,-.78,1.34),(0,.78,1.34),.047,wood)
        for sign in (-1,1):
            for j,m in enumerate((fabric,ivory,accent,ivory,fabric)):
                y0=-.65+j*.26
                panel_face([(sign*.79,y0,.11),(0,y0,1.34),(0,y0+.26,1.34),(sign*.79,y0+.26,.11)],m,'striped canvas')
        panel_face([(-.77,.64,.12),(0,.64,1.33),(.77,.64,.12)],accent,'tent liner')
        box(0,0,.09,1.55,1.43,.13,fabric,.06)
        ball(-.29,-.25,.20,.24,.21,.13,accent);ball(.24,-.16,.21,.26,.20,.15,leaf)
        for x in (-.39,0,.39):ball(x,-.72,.08,.07,.06,.048,ivory)

def panel_face(points,m,name):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],[list(range(len(points)))]);mesh.update()
    ob=bpy.data.objects.new(name,mesh);bpy.context.scene.collection.objects.link(ob);obj(ob,m)
    solid=ob.modifiers.new('Sewn thickness','SOLIDIFY');solid.thickness=.026
    return ob
def smile(x,y,z,width):
    for n in range(8):
        a=n/8;b=(n+1)/8
        rod((x+width*(a-.5),y,z+.047*(2*a-1)**2),(x+width*(b-.5),y,z+.047*(2*b-1)**2),.012,metal)
def rainbow(x,y,z,r):
    for j,m in enumerate((fabric,accent,leaf,sky)):
        radius=r-j*.052
        for n in range(10):
            a=n*pi/10;b=(n+1)*pi/10
            rod((x+radius*cos(a),y,z+radius*sin(a)),(x+radius*cos(b),y,z+radius*sin(b)),.029,m)
def furniture(k):
    if k>=16:
        expedition(k);return
    if k in (0,4):
        w=1.1 if k==0 else 2.08
        legs(w-.25,.63,.23,wood)
        box(0,0,.32,w,.87,.23,wood,.10)
        box(0,.31,.69,w-.13,.28,.73,fabric,.15)
        count=1 if k==0 else 3
        step=(w-.28)/count
        for i in range(count):
            x=(i-(count-1)/2)*step
            box(x,-.05,.49,step*.97,.69,.21,fabric,.095)
            o=box(x,.19,.77,step*.96,.20,.46,fabric,.10);o.rotation_euler.x=-.13
        for x in (-w/2+.085,w/2-.085):
            box(x,-.015,.60,.185,.85,.34,fabric,.09)
        o=box(-w*.23,.06,.76,.34,.14,.34,accent,.059);o.rotation_euler=(.17,-.27,.05)
        if k==0:
            for x in (-.29,.29):
                ball(x,.27,1.056,.137,.089,.134,fabric);ball(x,.191,1.085,.072,.026,.066,accent)
                ball(x*.48,.066,.89,.035,.023,.043,metal)
            ball(0,.056,.814,.060,.029,.041,metal)
            smile(0,.038,.755,.147)
        else:
            for j,x in enumerate((-.59,-.29,0,.29,.59)):
                ball(x,.26,1.0,.23,.13,.23, (leaf,sky,accent,fabric,accent)[j])
            penguin(w*.28,-.09,.565,.45)
    elif k==1:
        # A felt daisy rug with a stitched sun face.
        for j in range(12):
            a=j*pi/6
            o=ball(.86*cos(a),.52*sin(a),.031,.47,.31,.034,ivory if j%2 else accent)
            o.rotation_euler.z=a
        ball(0,0,.050,.88,.59,.046,accent)
        for x in (-.25,.25):ball(x,-.03,.094,.063,.084,.013,metal)
        for x in (-.43,.43):ball(x,-.17,.086,.112,.067,.009,fabric)
        for n in range(8):
            a=pi+pi*n/8;b=a+pi/8
            rod((.22*cos(a),-.11+.14*sin(a),.098),(.22*cos(b),-.11+.14*sin(b),.098),.017,metal)
    elif k==2:
        cyl(0,0,.045,.22,.20,.09,brass);cyl(0,0,.78,.025,.018,1.5,brass)
        ball(0,0,1.39,.085,.085,.105,wood)
        cyl(0,0,1.58,.33,.21,.37,ivory);cyl(0,0,1.405,.33,.33,.018,accent)
        cyl(0,0,1.78,.035,.025,.04,brass)
    elif k in (3,14,15):
        if k==14:
            for sign in (-1,1):
                o=ball(sign*.13,0,.559,.069,.035,.143,fabric);o.rotation_euler.y=sign*.22
            o=cyl(0,0,.28,.29,.29,.06,brass,48);o.rotation_euler.x=pi/2
            o=cyl(0,-.037,.28,.257,.257,.02,ivory,48);o.rotation_euler.x=pi/2
            for j in range(12):
                a=2*pi*j/12
                o=box(.212*sin(a),-.053,.28+.212*cos(a),.013,.008,.042,wood,.001);o.rotation_euler.y=a
            rod((0,-.063,.28),(.11,-.063,.35),.013,wood);rod((0,-.065,.28),(-.11,-.065,.40),.009,wood)
        else:
            w,h=(.98,.66) if k==3 else (.64,1.03)
            box(0,0,h/2,w,.06,h,wood,.025);box(0,-.038,h/2,w-.065,.03,h-.066,brass,.009)
            box(0,-.06,h/2,w-.095,.023,h-.10,ivory if k==3 else glass,.003)
            if k==3:
                box(0,-.075,h*.52,w*.75,.012,h*.59,sky,.002)
                ball(.17,-.085,h*.64,.072,.009,.07,accent)
                for x,z,rx,m in [(-.13,.29,.24,leaf),(.15,.26,.20,fabric)]:
                    o=box(x,-.089,z,rx,.012,rx,m,.003);o.rotation_euler.y=.74
                box(0,-.106,h*.32,w*.75,.012,.055,fabric,.001)
    elif k==5:
        legs(1.53,1.95,.24,wood)
        box(0,0,.28,1.65,2.13,.22,wood,.055)
        box(0,.97,.57,1.70,.16,.91,wood,.045);box(0,.866,.67,1.50,.09,.57,fabric,.075)
        box(0,0,.47,1.58,2.0,.25,ivory,.10)
        box(0,-.29,.59,1.60,1.38,.16,fabric,.07)
        box(0,-.73,.68,1.61,.28,.05,accent,.024)
        for j,m in enumerate((fabric,sky,leaf,accent)):
            box(0,-.59+j*.22,.685,1.52,.19,.035,m,.015)
        for x,r in ((-.48,.20),(-.22,.26),(.06,.28),(.35,.24),(.55,.17)):
            ball(x,.95,.94,r,.095,r,ivory)
        rainbow(0,.835,.74,.32)
        for x in (-.39,.39):box(x,.65,.64,.70,.40,.15,ivory,.065)
    elif k==6:
        box(0,0,.08,1.52,.66,.16,stone)
        box(0,.09,.65,1.38,.39,1.10,stone)
        box(0,-.118,.58,.84,.015,.74,metal)
        for i in (-1,1):box(i*.596,-.17,.58,.25,.26,.92,stone)
        box(0,-.08,1.10,1.39,.51,.21,stone)
        box(0,0,1.28,1.57,.63,.15,wood)
        for side in (-1,1):
            ball(side*.37,-.175,.70,.12,.065,.35,fabric)
        for x,h in [(-.22,.26),(0,.41),(.18,.30)]:
            rod((x,-.18,.23),(x,-.18,.36+h),.026,wood);ball(x,-.18,.36+h,.102,.072,.108,accent if x else leaf)
        rainbow(0,-.04,1.37,.27)
    elif k in (7,8,9):
        w,d,h={7:(1.19,.43,1.73),8:(1.33,.62,1.92),9:(1.24,.57,.91)}[k]
        box(0,.04,h/2,w,d-.06,h,wood,.035)
        box(0,0,h+.02,w+.08,d+.05,.08,wood)
        if k==7:
            for x,r in ((-.40,.19),(-.15,.25),(.14,.24),(.40,.19)):
                ball(x,.01,h+.055,r,.16,.14,sky)
            box(0,-d/2,.91,w-.11,.02,1.57,metal)
            for j in range(4):
                z=.12+j*.395;box(0,-.17,z,w,.26,.055,wood)
                books(-.43,-.27,z+.029,7 if j%2 else 9)
        elif k==8:
            for x in (-.37,.37):
                ball(x,-d/2-.045,h*.76,.143,.037,.18,accent)
                ball(x,-d/2-.078,h*.76,.060,.022,.06,ivory)
            for x in (-w*.245,w*.245):
                box(x,-d/2,h*.52,w*.46,.07,h*.93,wood,.019)
                box(x,-d/2-.04,h*.58,w*.36,.028,h*.63,wood,.016)
                ball(x*.33,-d/2-.087,.98,.027,.035,.027,brass)
        else:
            for j in range(3):
                z=.21+j*.255;box(0,-d/2,z,w-.08,.055,.219,(fabric,accent,leaf)[j])
                for x in (-.29,.29):rod((x-.045,-d/2-.068,z),(x+.045,-d/2-.068,z),.015,brass)
            vase(.36,.02,h+.07)
    elif k in (10,11,12):
        w,d,h={10:(1.35,.68,.48),11:(1.49,.73,.82),12:(.48,.48,.47)}[k]
        legs(w-.17,d-.14,h-.06,wood,.043)
        box(0,0,h-.045,w,d,.10,wood,.035)
        if k==12:
            ball(0,0,h+.045,w*.61,d*.61,.095,accent)
            for x in (-.15,.15):ball(x,.17,h+.045,.095,.095,.091,accent)
        if k==10:
            box(-.26,.01,h+.026,.35,.24,.053,fabric,.008);box(-.23,.02,h+.070,.28,.21,.035,ivory,.008)
            vase(.34,.01,h+.005)
        if k==11:
            box(.38,0,.62,.55,.60,.23,wood);rod((.30,-.32,.63),(.46,-.32,.63),.014,brass)
            box(-.15,-.05,h+.022,.46,.31,.036,fabric,.014)
            cyl(.54,.15,h+.105,.07,.084,.20,ivory)
    elif k==13:
        cyl(0,0,.20,.18,.26,.40,ivory);cyl(0,0,.40,.257,.257,.06,terracotta)
        for i in range(20):
            a=i*2.399;h=.55+.52*((i%6)/5);r=.15+.15*(i%3)/2
            pt=(r*cos(a),r*sin(a),h)
            rod((0,0,.38),pt,.012,leaf)
            o=ball(*pt,.09,.047,.20,leaf if i%3 else fabric);o.rotation_euler=(.52*sin(a),.52*cos(a),a)
def candle(x,y,z):
    cyl(x,y,z+.074,.046,.046,.148,ivory);cyl(x,y,z+.16,.012,.002,.04,flame)
def vase(x,y,z):
    ball(x,y,z+.092,.096,.096,.10,ivory);cyl(x,y,z+.17,.044,.04,.09,ivory)
    for i in range(4):
        a=1.6*i;end=(x+.075*cos(a),y+.075*sin(a),z+.30+.018*i)
        rod((x,y,z+.16),end,.006,leaf);ball(*end,.048,.042,.046,accent)
def materials(style):
    global fabric,wood,accent,ivory,leaf,brass,metal,stone,sky,glass,terracotta,flame,ice,jewel,beak
    fabric=material('Woven upholstery',['FC774D','52C9BB','9C73DD'][style],.83,grain=(75,65,46))
    wood=material('Oiled joinery',['E8B474','EEC495','DCAC87'][style],.36,grain=(1,25,13))
    accent=material('Ochre / linen',['FFD44F','FFB54D','FCA6BE'][style],.76,grain=(28,32,24))
    ivory=material('Warm ivory','FFF1D9',.68);leaf=material('Foliage','65BF87',.53)
    brass=material('Brushed brass','C4A16B',.28,.70);metal=material('Charcoal','35314C',.40)
    stone=material('Limestone','C5B5A2',.78,grain=(7,7,7));sky=material('Sky','78CCF3')
    glass=material('Silvered glass','AAC4C7',.16,.55);terracotta=material('Fired clay','AF7756')
    ice=material('Glacial ice','9FE7FA',.31);jewel=material('Crystal facets',['27C9E9','69A7FC','FF859C'][style],.23,.20)
    beak=material('Marigold felt','FBA13B')
    flame=material('Amber','FFB448');flame.node_tree.nodes['Principled BSDF'].inputs['Emission Color'].default_value=color('FC9B34');flame.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value=.6
def camera(top,direction,scale,focus):
    s=bpy.context.scene
    data=bpy.data.cameras.new('Orthographic');o=bpy.data.objects.new('Camera',data);s.collection.objects.link(o)
    o.location=Vector(focus)+direction*30;o.rotation_euler=(0,0,0) if top else (-direction).to_track_quat('-Z','Y').to_euler()
    data.type='ORTHO';data.ortho_scale=scale;s.camera=o
def sunlight():
    data=bpy.data.lights.new('Winter sun','SUN');data.energy=2.1;data.angle=.19;data.color=(1,.97,.91)
    o=bpy.data.objects.new('Winter sun',data);bpy.context.scene.collection.objects.link(o)
    o.rotation_euler=Vector((.4,.5,-.88)).to_track_quat('-Z','Y').to_euler()
def render(scene,res,name,rows=4):
    scene.render.resolution_x=res;scene.render.resolution_y=res*rows//4;scene.render.resolution_percentage=100
    scene.render.filepath=str(out/(name+'.png'));bpy.ops.render.render(write_still=True)
def atlas(style,view):
    scene=reset();materials(style);sunlight()
    top=view=='top'
    if view in ('reverse','ne','sw'):
        dx,dy={'reverse':(-1,1),'ne':(1,1),'sw':(-1,-1)}[view]
        direction=Vector((dx,dy,1)).normalized()
        right=Vector((-dy,dx,0)).normalized()
        up=direction.cross(right)
    else:
        direction=WORLD_Z if top else EYE
        right=Vector((1,0,0)) if top else RIGHT
        up=Vector((0,1,0)) if top else UP
    camera(top,direction,6*3.36,(0,0,0))
    for k in range(24):
        prev=set(scene.objects);furniture(k)
        offset=right*((k%4-1.5)*3.36)+up*((2.5-k//4)*3.36-(0 if top else .60))
        for o in set(scene.objects)-prev:o.location+=offset
    render(scene,1280,view+str(style),6)
if __name__=='__main__':
    views=sys.argv[sys.argv.index('--')+2:] or ['iso','top','reverse','ne','sw']
    for style in range(3):
        for view in views:atlas(style,view)
