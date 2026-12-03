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
    s.world.node_tree.nodes['Background'].inputs[1].default_value=.55
    s.view_settings.view_transform='AgX'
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
        for e,f in zip(palette.color_ramp.elements,[.68,1.22]):e.color=tuple(min(1,x*f) for x in color(h)[:3])+(1,)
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
    elif k==17: # Glacial lantern on a stepped brass plinth.
        cyl(0,0,.075,.32,.29,.15,wood,8);cyl(0,0,.18,.24,.18,.10,brass,8)
        for x,y,h,r,t in [(-.14,.02,.71,.105,-.18),(0,.08,1.28,.142,0),(.13,-.07,.83,.112,.22)]:
            crystal(x,y,.21,h,r,ice if t else jewel,t)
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
    elif k==23: # Open-front reading alcove made from staggered ice blocks.
        cyl(0,0,.068,.86,.86,.136,ice,32)
        for j,(r,z) in enumerate(((.77,.23),(.72,.48),(.55,.72),(.33,.91))):
            for i in range(12):
                a=2*pi*(i+.5*(j%2))/12
                if j<3 and sin(a)<-.63:continue
                part=box(r*cos(a),r*sin(a),z,r*.55,.228,.25,ivory if (i+j)%3 else ice,.044)
                part.rotation_euler.z=a+pi/2
        ball(0,0,1.02,.37,.36,.13,ivory)
        box(0,-.34,.20,.88,.62,.16,fabric,.09);ball(-.22,-.18,.35,.15,.15,.13,accent)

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
        if k==4:penguin(w*.28,-.09,.565,.43)
    elif k==1:
        w,d=2.62,1.72
        for scale,z,m in [(1,.015,ivory),(.96,.022,accent),(.91,.029,fabric),(.84,.036,ivory),(.815,.043,fabric)]:
            box(0,0,z,w*scale,d*scale,.009,m,.004)
        flake(0,0,.055,.39,ivory)
        for x in [-.85,.85]:
            o=box(x,0,.052,.20,.20,.008,accent,.002);o.rotation_euler.z=pi/4
        for y in (-.45,.45):
            for x in (-.84,-.6,-.36,-.12,.12,.36,.6,.84):
                o=box(x,y,.052,.07,.07,.008,ivory,.002);o.rotation_euler.z=pi/4
        for sign in (-1,1):
            for j in range(24):box(sign*(w/2+.022),-.79+j*.068,.012,.08,.026,.015,ivory,.002)
    elif k==2:
        cyl(0,0,.045,.22,.20,.09,brass);cyl(0,0,.78,.025,.018,1.5,brass)
        ball(0,0,1.39,.085,.085,.105,wood)
        cyl(0,0,1.58,.33,.21,.37,ivory);cyl(0,0,1.405,.33,.33,.018,accent)
        cyl(0,0,1.78,.035,.025,.04,brass)
    elif k in (3,14,15):
        if k==14:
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
        flake(0,-.23,.681,.39,ivory)
        for x in (-.39,.39):box(x,.65,.64,.70,.40,.15,ivory,.065)
    elif k==6:
        box(0,0,.08,1.52,.66,.16,stone)
        box(0,.09,.65,1.38,.39,1.10,stone)
        box(0,-.118,.58,.84,.015,.74,metal)
        for i in (-1,1):box(i*.596,-.17,.58,.25,.26,.92,stone)
        box(0,-.08,1.10,1.39,.51,.21,stone)
        box(0,0,1.28,1.57,.63,.15,wood)
        for x,h in [(-.22,.26),(0,.41),(.18,.30)]:
            ball(x,-.18,.28,.15,.10,.07,wood);cyl(x,-.175,.28+h/2,.097,.002,h,flame)
        candle(-.48,0,1.36);candle(-.30,.02,1.36)
    elif k in (7,8,9):
        w,d,h={7:(1.19,.43,1.73),8:(1.33,.62,1.92),9:(1.24,.57,.91)}[k]
        box(0,.04,h/2,w,d-.06,h,wood,.035)
        box(0,0,h+.02,w+.08,d+.05,.08,wood)
        if k==7:
            box(0,-d/2,.91,w-.11,.02,1.57,metal)
            for j in range(4):
                z=.12+j*.395;box(0,-.17,z,w,.26,.055,wood)
                books(-.43,-.27,z+.029,7 if j%2 else 9)
        elif k==8:
            for x in (-w*.245,w*.245):
                box(x,-d/2,h*.52,w*.46,.07,h*.93,wood,.019)
                box(x,-d/2-.04,h*.58,w*.36,.028,h*.63,wood,.016)
                ball(x*.33,-d/2-.087,.98,.027,.035,.027,brass)
        else:
            for j in range(3):
                z=.21+j*.255;box(0,-d/2,z,w-.08,.055,.219,wood)
                for x in (-.29,.29):rod((x-.045,-d/2-.068,z),(x+.045,-d/2-.068,z),.015,brass)
            vase(.36,.02,h+.07)
    elif k in (10,11,12):
        w,d,h={10:(1.35,.68,.48),11:(1.49,.73,.82),12:(.48,.48,.47)}[k]
        legs(w-.17,d-.14,h-.06,wood,.043)
        box(0,0,h-.045,w,d,.10,wood,.035)
        if k==12:box(0,0,h+.017,w,d,.09,fabric,.041)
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
    fabric=material('Woven upholstery',['187E8D','3C81CE','C84459'][style],.83,grain=(75,65,46))
    wood=material('Oiled joinery',['BD7847','94B9CC','97502F'][style],.36,grain=(1,25,13))
    accent=material('Ochre / linen',['FFB834','87E9EF','FFBF48'][style],.76,grain=(28,32,24))
    ivory=material('Warm ivory','FFF4D9',.68);leaf=material('Foliage','298B77',.53)
    brass=material('Brushed brass','C4A16B',.28,.70);metal=material('Charcoal','26364B',.40)
    stone=material('Limestone','C5B5A2',.78,grain=(7,7,7));sky=material('Sky','78CCF3')
    glass=material('Silvered glass','AAC4C7',.16,.55);terracotta=material('Fired clay','AF7756')
    ice=material('Glacial ice','9FE7FA',.31);jewel=material('Crystal facets',['27C9E9','69A7FC','FF859C'][style],.23,.20)
    beak=material('Marigold felt','FFAC37')
    flame=material('Amber','FFB448');flame.node_tree.nodes['Principled BSDF'].inputs['Emission Color'].default_value=color('FC9B34');flame.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value=.6
def camera(top,scale,focus):
    s=bpy.context.scene;direction=WORLD_Z if top else EYE
    data=bpy.data.cameras.new('Orthographic');o=bpy.data.objects.new('Camera',data);s.collection.objects.link(o)
    o.location=Vector(focus)+direction*30;o.rotation_euler=(0,0,0) if top else (-direction).to_track_quat('-Z','Y').to_euler()
    data.type='ORTHO';data.ortho_scale=scale;s.camera=o
def sunlight():
    data=bpy.data.lights.new('Winter sun','SUN');data.energy=3.0;data.angle=.19;data.color=(1,.88,.72)
    o=bpy.data.objects.new('Winter sun',data);bpy.context.scene.collection.objects.link(o)
    o.rotation_euler=Vector((.4,.5,-.88)).to_track_quat('-Z','Y').to_euler()
def render(scene,res,name,rows=4):
    scene.render.resolution_x=res;scene.render.resolution_y=res*rows//4;scene.render.resolution_percentage=100
    scene.render.filepath=str(out/(name+'.png'));bpy.ops.render.render(write_still=True)
def atlas(style,top):
    scene=reset();materials(style);sunlight();camera(top,6*3.36,(0,0,0))
    right=Vector((1,0,0)) if top else RIGHT
    up=Vector((0,1,0)) if top else UP
    for k in range(24):
        prev=set(scene.objects);furniture(k)
        offset=right*((k%4-1.5)*3.36)+up*((2.5-k//4)*3.36-(0 if top else .60))
        for o in set(scene.objects)-prev:o.location+=offset
    render(scene,1280,('top' if top else 'iso')+str(style),6)
def mountains(x,coords,m):
    mesh=bpy.data.meshes.new('Alpine ridge')
    verts=[(x,y,z) for y,z in coords];mesh.from_pydata(verts,[],[list(range(len(verts)))]);mesh.update()
    o=bpy.data.objects.new('Distant ridge',mesh);bpy.context.scene.collection.objects.link(o);obj(o,m)
def shell(theme):
    s=reset();materials([0,1,0,1,2][theme]);sunlight()
    camera(False,9.7,UP*((360-295)*9.7/720))
    wall=material('Plaster',['C1E5F5','AFE4F0','F5C5CE','B8EADE','EDD3AE'][theme],.89,grain=(5,5,5))
    panel=material('Painted wainscot',['398EA2','568DB9','B75475','368D90','A66848'][theme],.56)
    trim=material('Window casings','E6DCC4',.54)
    floorwood=['B58C64','AB9E8E','B8916D','BB9E79','987651'][theme]
    shades=[]
    for m in [.91,.97,1.03,1.07]:
        h=''.join('%02x'%min(255,int(int(floorwood[i:i+2],16)*m)) for i in (0,2,4))
        shades.append(material('Floorboard',h,.44,grain=(1,28,11)))
    box(0,0,-.145,6.16,6.16,.28,wood,.045)
    for j in range(20):
        y=-3+.15+j*.30;x=-3
        while x<2.998:
            end=min(3,x+(1.72 if x>-2.999 else [.62,1.20,1.72][j%3]))
            box((x+end)/2,y,-.018,end-x-.009,.292,.041,shades[(j+int(3*x))%4],.006);x=end
    # Window recess on the left; a paneled door anchors the opposite wall.
    H=2.78
    def left(y0,y1,z0,z1,m):box(-3.03,(y0+y1)/2,(z0+z1)/2,.15,y1-y0,z1-z0,m,.012)
    for a,b,z,Z in [(-3,3,0,1.00),(-3,3,2.44,H),(-3,-1.72,1,2.44),(.68,3,1,2.44)]:left(a,b,z,Z,wall)
    box(0,3.03,H/2,6.17,.15,H,wall,.012)
    for i in range(2):
        if i:
            box(0,2.932,.39,6,.10,.78,panel);box(0,2.867,.79,6,.10,.07,trim);box(0,2.868,.09,6,.12,.16,trim)
        else:
            box(-2.932,0,.39,.10,6,.78,panel);box(-2.867,0,.79,.10,6,.07,trim);box(-2.868,0,.09,.12,6,.16,trim)
        for j in range(11):
            t=-2.88+j*.57
            if i:box(t,2.869,.42,.042,.039,.59,panel,.008)
            else:box(-2.869,t,.42,.039,.042,.59,panel,.008)
    box(-3.13,-.52,1.72,.04,2.45,1.46,sky)
    for j,(x,m,c) in enumerate([(-3.09,ivory,[1.5,1.65,2,1.72,1.94,1.73,1.57]),(-3.07,fabric,[1.28,1.49,1.43,1.66,1.55,1.36,1.49])]):
        mountains(x,[(-1.73,1.0),(.69,1.0)]+[(-1.73+i*2.42/6,z) for i,z in reversed(list(enumerate(c)))],m)
    for y in (-1.75,-.52,.71):box(-2.90,y,1.73,.15,.075,1.56,trim,.009)
    for z in (1.00,1.83,2.45):box(-2.90,-.52,z,.15,2.57,.08,trim,.010)
    box(-2.855,-.52,.945,.28,2.67,.099,wood,.015)
    for x in (1.00,1.99):box(x,2.83,1.04,.083,.18,2.09,trim)
    box(1.495,2.81,2.07,1.09,.19,.09,trim)
    box(1.495,2.84,1.02,.89,.10,2.00,wood)
    for z,h in ((.47,.58),(1.42,.86)):
        box(1.495,2.774,z,.68,.045,h,wood,.023)
    ball(1.77,2.705,1.01,.042,.046,.042,brass)
    for y in (-2.99,2.98):box(-2.95,y,H/2,.17,.16,H+.04,trim,.016)
    box(2.99,2.99,H/2,.16,.16,H+.04,trim,.016)
    box(-3.01,0,H,.20,6.18,.15,wood,.018);box(0,3.01,H,6.22,.20,.15,wood,.018)
    # Snow lingers on the exposed eaves of the cutaway. Ice blocks carry the
    # foundation, and a string of warm lights follows the village roofline.
    for n in range(12):
        t=-2.77+n*.505
        for x,y in ((t,3.04),(-3.04,t)):
            ball(x,y,2.89,.36 if y==3.04 else .14,.14 if y==3.04 else .36,.10+(n%3)*.025,ivory)
        for x,y in ((t,-3.085),(3.085,t)):
            box(x,y,-.15,.48 if y<0 and x!=3.085 else .09,.48 if x==3.085 else .09,.20,ice,.038)
    for n in range(18):
        x=-2.78+n*.317;z=2.62+.085*cos(n*pi/4)
        if n:
            rod((x-.317,2.86,2.62+.085*cos((n-1)*pi/4)),(x,2.86,z),.018,leaf)
        if n%2==0:
            rod((x,2.86,z),(x,2.86,z-.11),.014,brass)
            ball(x,2.85,z-.15,.060,.056,.076,[accent,jewel,flame][(n//2)%3])
    for y in (-1.83,.79):
        box(-2.82,y,1.73,.08,.18,1.42,panel,.026)
    render(s,800,'shell'+str(theme))
if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+2:]
    if not args or 'furniture' in args:
        for style in range(3):
            for top in (False,True):atlas(style,top)
    if not args or 'rooms' in args:
        for theme in range(5):shell(theme)
