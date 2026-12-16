"""Render the eight Lounge finishes in the same units and poses as bake_front.
blender -b --factory-startup -P tools/house/bake_luxe.py -- /tmp/lounge --catalog
node tools/house/pack_front.cjs /tmp/lounge --luxe
"""
import sys
from math import sin, cos, pi, radians
from pathlib import Path
import bpy
from mathutils import Vector

target = Path(sys.argv[sys.argv.index("--")+1]).resolve()
target.mkdir(exist_ok=True, parents=True)
assert "--catalog" in sys.argv
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.dont_write_bytecode = True
import bake_portrait as m
from bake_portrait import scene, box, oval, line, finish, cushion

gold = finish("ecb85b", "metal")
bronze = finish("9d663a", "metal")
cream = finish("fff4df")
silk = finish("d9a452")
jade = finish("124e4e")
petrol = finish("0a363a")
pearl = finish("e5dac0")
marble = finish("293538", "stone")
for stop, tint in [(.47, "152729"), (.485, "c89f66"), (.493, "717369"), (.51, "253334")]:
    marble.node_tree.nodes.get("Color Ramp").color_ramp.elements.new(stop).color=m.color(tint)
for mat in (cream, jade, silk):
    mat.node_tree.nodes.get("Principled BSDF").inputs["Sheen Weight"].default_value=.23

roots=[]
def piece(name):
    m.group=bpy.data.objects.new(name,None)
    scene.collection.objects.link(m.group)
    roots.append(m.group)

# Deep channels wrap around the arms and bookend the bench cushion.
def seat(w,n,fabric,trim):
    box(0,0,.101,w-.115,.95,.15,bronze,.07)
    box(0,0,.156,w-.075,.99,.055,gold,.025)
    box(0,0,.27,w,1.04,.21,fabric,.094)
    box(0,.386,.59,w,.265,.73,fabric,.124)
    for i in range(n):
        x=(i-(n-1)*.5)*(w-.03)/n
        box(x,.345,.594,w/n+.014,.34,.785-.05*abs(2*x/w)**2,fabric,.114)
    for side in (-1,1):
        x=side*(w/2-.103)
        box(x,-.049,.515,.206,.94,.43,fabric,.102)
        for j in range(5):
            box(x,.24-j*.163,.545+.013*(j-3)**2,.209,.196,.431,fabric,.092)
    m.pillow(0,-.135,.411,w-.373,.76,fabric,h=.205)
    if n>8:
        for s in (-1,1):
            cushion(s*.866,.057,.741,.464,.462,trim,-.15*s)
            cushion(s*.624,-.084,.68,.39,.352,silk,.15*s)
        cushion(0,.061,.649,.6,.263,jade)
    else:
        cushion(.02,.031,.715,.459,.399,trim,-.15)

piece("Cloud")
seat(2.55,13,cream,jade)
piece("Reading")
seat(1.09,6,jade,cream)

piece("Wool")
for i,(gap,mat) in enumerate([(0,petrol),(.028,silk),(.048,cream),(.062,jade),
                              (.137,silk),(.156,pearl),(.203,silk),(.214,cream)]):
    box(0,0,.012+i*.003,2.77-gap*2,1.85-gap*2,.022,mat,.009)
for side in (-1,1):
    for i in range(-8,9):
        box(i*.145,.827*side,.038,.054,.054,.006,silk,.002,pi/4)
    for i in range(-5,6):
        box(1.286*side,i*.145,.038,.054,.054,.006,silk,.002,pi/4)
    for j in range(4):
        dx=j*.049
        for end in (-1,1):
            line([(side*(.63+dx),end*.709,.048),(side*1.167,end*(.17+dx),.048)],.008,silk)

def ribbed(x,y,z,w,d,h,mat,ribs):
    oval(x,y,z+h*.5,w,d,h,mat)
    for i in range(ribs):
        a=2*pi*i/ribs
        oval(x+w*.49*cos(a),y+d*.49*sin(a),z+h*.5,.032,.032,h,mat)
    for b in (.024,h-.024):
        oval(x,y,z+b,w+.045,d+.045,.044,gold)

def flowers(x,y,z):
    oval(x,y,z+.087,.208,.208,.18,gold,True)
    oval(x,y,z+.159,.135,.135,.063,bronze)
    for i in range(15):
        a=i*2.4
        px,py=x+.128*cos(a)*i/15,y+.128*sin(a)*i/15
        pz=z+.294-i*.0055
        line([(x,y,z+.16),(px,py,pz)],.004,jade)
        for k in range(5):
            oval(px+.024*cos(k*1.257),py+.024*sin(k*1.257),pz,.055,.055,.06,cream,True)
        oval(px,py,pz+.019,.043,.043,.038,pearl,True)

piece("Travertine")
ribbed(0,0,.015,1.01,.56,.312,m.walnut,68)
oval(0,0,.342,1.40,.835,.039,gold)
oval(0,0,.39,1.43,.86,.077,marble)
flowers(.181,.063,.429)
m.stack(-.308,.007,.431)
m.candle(-.026,-.151,.429,.95)

piece("Brass")
oval(0,0,.05,.446,.446,.1,marble)
oval(0,0,.106,.415,.415,.022,gold)
oval(0,0,.779,.047,.047,1.358,gold)
for a,h in [(0,1.076),(pi,1.296),(-pi/2,1.59)]:
    x,y=.147*cos(a),.147*sin(a)
    line([(0,0,h-.217),(x,y,h-.163),(x,y,h)],.018,gold)
    oval(x,y,h-.092,.124,.124,.104,gold)
    oval(x,y,h,.26,.26,.26,m.glow,True)

piece("Olive")
ribbed(0,0,.018,.439,.439,.473,bronze,39)
oval(0,0,.494,.42,.42,.012,m.walnut)
for i in range(34):
    a=i*2.4
    u=.318-.007*i
    z=.87+i*.029
    x,y=cos(a)*u,sin(a)*u
    line([(0,0,.44),(.32*x,.32*y,z-.285),(x,y,z)],.009,m.leaf[0])
    for j in range(5):
        b=a+j*1.2566
        leaf=oval(x+.071*cos(b),y+.071*sin(b),z+.032*j,
                  .225,.126,.044,m.leaf[(i+j)%5],True)
        leaf.rotation_euler=(.25,-.44,b)

piece("Print")
for i,(w,h,mat) in enumerate([(1.63,1.06,gold),(1.576,1.006,petrol),
                              (1.523,.953,cream),(1.46,.89,gold),(1.43,.86,petrol)]):
    box(0,-.012*i,.53,w,.036,h,mat,.005)
oval(.173,-.071,.692,.379,.379,.012,silk).rotation_euler.x=pi/2
for i,mat in enumerate((m.sand, jade, bronze, petrol)):
    y=-.08-.005*i
    ridge=[(x,y,.581-.091*i+.089*sin(x*5+i*2)+.047*cos(x*9+i)) for x in
           [-.715+j*.0143 for j in range(101)]]
    line(ridge,.006,gold)
    verts=[(-.715,y,.1)]+ridge+[(.715,y,.1)]
    mesh=bpy.data.meshes.new("Ridge")
    mesh.from_pydata(verts,[],[tuple(reversed(range(len(verts))))])
    scene.collection.objects.link(m.obj(bpy.data.objects.new("Ridge",mesh),mat))

piece("Hearth")
box(0,.008,.595,2.14,.547,1.157,marble,.029)
box(0,0,.068,2.19,.61,.135,gold)
box(0,0,1.173,2.186,.59,.06,gold)
box(0,0,1.239,2.19,.61,.104,marble)
box(0,-.27,.614,1.818,.043,.868,gold)
box(0,-.289,.614,1.751,.032,.801,m.onyx)
amber=finish("ff7411","light")
for i in range(31):
    x=(i-15)*.053
    h=.235+.12*sin(i*2.511)+.083*cos(i*4.57)
    oval(x,-.313,.24+h*.44,.096,.023,h,amber,True)
    oval(x,-.329,.25+h*.22,.09,.02,h*.63,m.glow,True)
flowers(.695,0,1.29)
for i in range(3):
    m.candle(-.86+.181*i,0,1.29,1.39+i*.45)

scene.render.resolution_x,scene.render.resolution_y=2880,1440
scene.render.image_settings.file_format="PNG"
scene.render.image_settings.color_mode="RGBA"
scene.render.image_settings.compression=8
scene.camera.data.ortho_scale=4*3.6
scene.cycles.samples=20
scene.cycles.use_adaptive_sampling=True
scene.cycles.adaptive_threshold=.055
scene.cycles.adaptive_min_samples=5
scene.cycles.sample_clamp_indirect=2.5
m.sun.data.energy=3.6
for turn in range(5):
    top=turn==4
    pitch=pi/2 if top else radians(18)
    eye=Vector((0,-cos(pitch),sin(pitch)))
    up=Vector((0,sin(pitch),cos(pitch)))
    scene.camera.location=eye*34
    scene.camera.rotation_euler=(0,0,0) if top else (-eye).to_track_quat('-Z','Y').to_euler()
    for i,root in enumerate(roots):
        root.location=Vector(((i%4-1.5)*3.6,0,0))+up*((.5-i//4)*3.6-(0 if top else .76))
        yaw=0 if top or i==2 else (0,16,0,-16)[turn]
        root.rotation_euler.z=-turn*pi/2+radians(yaw)
    scene.render.filepath=str(target/("luxe%d.png"%turn))
    bpy.ops.render.render(write_still=True)
