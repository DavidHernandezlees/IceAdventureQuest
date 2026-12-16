"""Bake four view-dependent faces per model for the front camera.
blender -b --factory-startup -P tools/house/bake_front.py -- build-house/front --catalog
Run pack_front.cjs on the same directory after rendering.
"""
import bpy
import sys
from math import pi, sin, cos, radians
from mathutils import Vector
from pathlib import Path

root = Path(__file__).resolve().parents[2]
target = Path(sys.argv[sys.argv.index("--")+1]).resolve()
target.mkdir(parents=True, exist_ok=True)
sys.dont_write_bytecode = True
sys.path.insert(0, str(root / "tools"))
import render_interior as toys

if "--catalog" in sys.argv:
    sys.path.insert(0, str(root / "tools/house"))
    import bake_portrait
scene = bpy.context.scene
models = [bpy.data.objects["Furniture %d" % n].users_collection[0] for n in range(24,48)]
for item in list(scene.objects):
    if item.type not in ('LIGHT','CAMERA'):
        item.hide_render = True
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'
scene.cycles.samples = 24
scene.render.film_transparent = True
scene.render.resolution_percentage = 100
scene.camera.data.type = 'ORTHO'
scene.camera.data.ortho_scale = 6*3.6
scene.view_settings.look = 'AgX - Medium High Contrast'
sun = next(o for o in scene.objects if o.type=='LIGHT')
sun.rotation_euler = Vector((.58,.43,-.8)).to_track_quat('-Z','Y').to_euler()
sun.data.energy = 3.35

def material(suffix):
    return next(m for m in bpy.data.materials if m.name.endswith(suffix))

walnut, oak, teak, brass, black, linen, shade, warm, green, clay, sage = map(
    material, "71452f bc8f62 99613b e8ad57 20262a eee3cd 454545 ffcb75 374c3d b36340 859079".split())
def plate(collection,x,y,z,w,d,h,mat):
    mesh=bpy.data.meshes.new("Detail")
    mesh.from_pydata([(i*w/2,j*d/2,k*h/2) for k in (-1,1) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],[],
        [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)])
    o=bpy.data.objects.new("Detail",mesh)
    collection.objects.link(o)
    o.location=(x,y,z)
    mesh.materials.append(mat)
    if min(w,d,h)>.01:
        mod=o.modifiers.new("Edge highlight","BEVEL")
        mod.width=.004
        mod.segments=3
        mod.harden_normals=True
    return o

# Cabinet doors, pulls and decorative surfaces below the overhead cut plane.
for k,width,depth,h,count in [(7,.62,.48,.57,2),(8,1.72,.64,1.5,4),(9,1.84,.49,.78,4),
                               (10,2.32,.53,.53,5),(11,2.38,1.03,.89,5),(12,2.29,.8,.89,4),
                               (13,1.95,.76,.89,4),(16,1.62,.65,.89,4),(20,1.6,.42,1.46,3)]:
    coll=models[k]
    y=-depth/2
    finish=sage if k in (12,13) else oak if k in (7,8,11,16) else teak
    for i in range(count):
        x=(i-(count-1)/2)*width/count
        if k==12 and i in (1,2):
            continue
        plate(coll,x,y-.01,h/2+.03,width/count-.018,.027,h-.09,finish)
        if k in (7,8,9,11,16):
            for sign in (-1,1):
                plate(coll,x+sign*(width/count/2-.029),y-.026,h/2+.03,.028,.012,h-.096,finish)
                plate(coll,x,y-.026,h/2+.03+sign*(h/2-.064),width/count-.038,.012,.027,finish)
        plate(coll,x,y-.039,h*.82,.15,.026,.018,brass)
    if k==12:
        plate(coll,0,y-.02,.49,1.12,.034,.73,black)
        plate(coll,0,y-.045,.445,.99,.02,.433,shade)
        plate(coll,0,y-.064,.69,.91,.025,.026,brass)
    if k==20:
        for level in range(3):
            z=.1+level*.43
            plate(coll,0,y-.03,z+.19,1.52,.044,.38,walnut)
            for i in range(19):
                bh=.20+.13*abs(cos(i*level+i*2.1))
                plate(coll,(i-9)*.078,y-.07,z+bh/2,.068,.077,bh,[green,linen,clay,sage,black,oak][(7*i+level)%6])
plate(models[23],0,-.304,.55,1.76,.03,.62,black)
for i in range(33):
    h=.13+.135*sin(4*i)**2
    plate(models[23],(i-16)*.048,-.33,.26+h*.5,.04,.03,h,warm)
# A framed landscape, composed from overlapping bands and a brass sun.
art=models[22]
plate(art,0,-.068,.50,1.55,.032,.93,linen)
def silhouette(points,y,mat):
    mesh=bpy.data.meshes.new("Landscape")
    mesh.from_pydata([(x,y,z) for x,z in points],[],[list(range(len(points)))])
    mesh.materials.append(mat)
    art.objects.link(bpy.data.objects.new("Landscape",mesh))
silhouette([(.28+.16*cos(a*pi/32),.68+.16*sin(a*pi/32)) for a in range(64)],-.088,clay)
for i,m in enumerate([oak,sage,green]):
    silhouette([(-.73,.09),(.73,.09)]+[(x,.56-.123*i+.09*sin(x*4+i*2)+.03*cos(x*8+i*2))
                for x in [.73-j*.0146 for j in range(101)]],-.092-i*.005,m)

def bake(collections,tag,cell):
    scene.cycles.use_denoising=True
    scene.cycles.denoiser="OPENIMAGEDENOISE"
    scene.cycles.use_adaptive_sampling=True
    scene.cycles.adaptive_threshold=.045
    scene.cycles.adaptive_min_samples=4
    scene.cycles.max_bounces=3
    scene.cycles.sample_clamp_indirect=2.5
    scene.render.threads_mode="AUTO"
    scene.render.image_settings.compression=8
    scene.render.resolution_x=cell*4
    scene.render.resolution_y=cell*6
    instances=[]
    pitch=radians(18)
    eye=Vector((0,-cos(pitch),sin(pitch)))
    up=Vector((0,sin(pitch),cos(pitch)))
    scene.camera.location=eye*34
    scene.camera.rotation_euler=(-eye).to_track_quat('-Z','Y').to_euler()
    for i,coll in enumerate(collections):
        inst=bpy.data.objects.new(coll.name,None)
        inst.instance_type='COLLECTION'
        inst.instance_collection=coll
        scene.collection.objects.link(inst)
        inst.location=Vector(((i%4-1.5)*3.6,0,0))+up*((2.5-i//4)*3.6-.76)
        instances.append(inst)
    for turn in range(4):
        if "--resume" in sys.argv and (target/(tag+str(turn)+".png")).is_file(): continue
        for i,obj in enumerate(instances):
            # Side-facing pieces turn in towards the central sightline.
            rug=1 if tag=="toys" else 2
            yaw=0 if i==rug else (0,16,0,-16)[turn]
            obj.rotation_euler.z=-turn*pi/2+radians(yaw)
        scene.render.filepath=str(target / (tag+str(turn)+".png"))
        bpy.ops.render.render(write_still=True)
    for inst in instances:
        bpy.data.objects.remove(inst,do_unlink=True)

if "--toys" not in sys.argv:
    bake(models,"home",864)
if "--home" not in sys.argv:
    # Drop the complex apartment before constructing the original accessories.
    scene=toys.reset()
    scene.cycles.samples=20
    scene.view_settings.view_transform="AgX"
    scene.view_settings.look="AgX - Medium High Contrast"
    toys.camera(False,toys.EYE,6*3.6,(0,0,0))
    toys.sunlight()
    toys.materials(0)
    original=[]
    for k in range(24):
        before=set(scene.objects)
        toys.furniture(k)
        coll=bpy.data.collections.new("Toy %02d"%k)
        for part in set(scene.objects)-before:
            coll.objects.link(part)
            scene.collection.objects.unlink(part)
        original.append(coll)
    bake(original,"toys",648)
