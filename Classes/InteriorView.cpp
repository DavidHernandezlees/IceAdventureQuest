#include "InteriorView.h"
#include "InteriorWallpaper.h"
#include "HouseShell.h"
#include "renderer/ccShaders.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

USING_NS_CC;
namespace interior {
namespace {
#include "InteriorSprites.inc"
#include "PortraitModels.inc"
struct FrontTile {
    int page,x,y,width,height,dx,dy,pixelsPerMetre;
};
#include "LuxeSprites.inc"
static_assert(sizeof(luxeTiles)/sizeof(*luxeTiles)==8,"Incomplete Luxe artwork");
Sprite *luxeSprite(const FrontTile &tile) {
    return Sprite::create("interior/front/luxe"+std::to_string(tile.page)+".webp",
                          Rect(tile.x,tile.y,tile.width,tile.height));
}
constexpr float tileMetres=3.36f;
bool builtInModel(int kind) {
    const auto &f=ice::furnishings[kind];
    return kind>=ice::Cloud && kind<=ice::Hearth && f.art<0 &&
           std::strcmp(f.image,modelSources[kind-ice::Cloud])==0;
}
Sprite *model(int kind,int style,Vec2 &offset,float &pixels) {
    const auto &f=ice::furnishings[kind];
    if(style==ice::luxeStyle) {
        const auto &tile=luxeTiles[ice::luxeIndex(kind)][4];
        pixels=tile.pixelsPerMetre*tileMetres;
        offset={float(tile.dx),float(tile.dy)};
        return luxeSprite(tile);
    }
    if(builtInModel(kind)) {
        pixels=512;
        int n=kind-ice::Cloud;
        float x=std::ceil(f.shape.width*pixels/(2*tileMetres))+3;
        float y=std::ceil(f.shape.depth*pixels/(2*tileMetres))+3;
        return Sprite::create(n<12?"interior/portrait/furniture0.webp":"interior/portrait/furniture1.webp",
            Rect((n%4+.5f)*pixels-x,((n%12)/4+.5f)*pixels-y,2*x,2*y));
    }
    pixels=320;
    auto r=f.art<0?f.crop[1]:spriteRects[1][style][f.art];
    offset={r[0]+r[2]*.5f-pixels*.5f,pixels*.5f-r[1]-r[3]*.5f};
    if(f.art<0) return Sprite::create(std::string("interior/custom/")+f.image+"-top.png",Rect(r[0],r[1],r[2],r[3]));
    return Sprite::create("interior/iso/top"+std::to_string(style)+".webp",
        Rect((f.art%4)*pixels+r[0],(f.art/4)*pixels+r[1],r[2],r[3]));
}
Color3B finishColor(int kind,int style) {
    if(ice::furnishings[kind].art>=0 || style==0 || style==ice::luxeStyle) return Color3B::WHITE;
    return style==1?Color3B(189,245,226):Color3B(251,203,232);
}
int depth(const ice::PlacedItem &p) {
    if(ice::furnishings[p.kind].placement=='r') return 10;
    return p.onWall()?30:20;
}
Vec2 position(const ice::PlacedItem &p,int id) {
    auto q=ice::roomPosition(p,id);
    return planPoint(q.x,q.y,id);
}
}
namespace {
#include "FrontSprites.inc"
static_assert(sizeof(frontTiles)/sizeof(*frontTiles)==ice::Hearth+1,"Incomplete front camera artwork");
int frontModel(int kind) {
    return builtInModel(kind)?kind:ice::furnishings[kind].art;
}
Sprite *frontSprite(int id,const FrontTile &tile) {
    const std::string sheet=id<ice::Cloud?"toys":"home";
    return Sprite::create("interior/front/"+sheet+std::to_string(tile.page)+".webp",
                          Rect(tile.x,tile.y,tile.width,tile.height));
}
Color3B frontColor(int kind,int style) {
    if (ice::furnishings[kind].art>=0 && style)
        return style==1?Color3B(164,255,227):Color3B(231,186,255);
    return finishColor(kind,style);
}
// Cocos batches sprite vertices in world space. Pair its projection-only
// vertex shader with the alpha-mask fragment shader to avoid a second transform.
GLProgramState *outlineShader() {
    const char *key="ice.petHome.outline";
    auto cache=GLProgramCache::getInstance();
    auto program=cache->getGLProgram(key);
    if (!program) {
        program=GLProgram::createWithByteArrays(ccPositionTextureColor_noMVP_vert,ccPositionTextureA8Color_frag);
        if (!program) return nullptr;
        cache->addGLProgram(program,key);
#if CC_ENABLE_CACHE_TEXTURE_DATA
        Director::getInstance()->getEventDispatcher()->addCustomEventListener(EVENT_RENDERER_RECREATED,
            [key](EventCustom *) {
                auto p=GLProgramCache::getInstance()->getGLProgram(key);
                if (!p) return;
                p->reset();
                p->initWithByteArrays(ccPositionTextureColor_noMVP_vert,ccPositionTextureA8Color_frag);
                p->link();
                p->updateUniforms();
            });
#endif
    }
    return GLProgramState::getOrCreateWithGLProgram(program);
}
void selection(Node *node,Sprite *sprite,bool valid) {
    // Trace the actual alpha silhouette, including cutouts and mirrored
    // edges. Reuse the existing atlas and keep the stroke in screen units.
    auto shader=outlineShader();
    if (!shader) return;
    const float radius=4.5f/node->getParent()->getScale();
    for (int i=0;i<8;++i) {
        auto rim=Sprite::createWithTexture(sprite->getTexture(),sprite->getTextureRect());
        rim->setGLProgramState(shader);
        rim->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
        rim->setOpacityModifyRGB(false);
        rim->setFlippedX(sprite->isFlippedX());
        rim->setScale(sprite->getScaleX(),sprite->getScaleY());
        rim->setRotation(sprite->getRotation());
        rim->setPosition(sprite->getPosition()+Vec2::forAngle(i*.78539816f)*radius);
        rim->setColor(valid?Color3B(255,248,199):Color3B(255,83,60));
        node->addChild(rim,1);
    }
}
}

void releaseFurniturePages(bool all) {
    // A page can be shared by many pieces. Keep live orientations cached
    // and trim unused pages once the previous frame's sprites are released.
    auto cache=Director::getInstance()->getTextureCache();
    auto trim=[&](const std::string &prefix,int pages) {
        for(int i=0;i<pages;++i) {
            const auto path="interior/front/"+prefix+std::to_string(i)+".webp";
            auto texture=cache->getTextureForKey(path);
            if (texture && (all || texture->getReferenceCount()==1)) cache->removeTextureForKey(path);
        }
    };
    for(int set=0;set<2;++set) {
        int pages=0;
        for(int k=set?int(ice::Cloud):0;k<=(set?int(ice::Hearth):ice::Cloud-1);++k)
            for(const auto &tile:frontTiles[k]) pages=std::max(pages,tile.page+1);
        trim(set?"home":"toys",pages);
    }
    int pages=0;
    for(const auto &model:luxeTiles)
        for(const auto &tile:model) pages=std::max(pages,tile.page+1);
    trim("luxe",pages);
}
int backdropId(int id) {
    // Playhouse Studio also supports rooms without a dedicated backdrop.
    return id>ice::Dining?int(ice::Lounge):id;
}
void frontRoom(Node *parent,int id,int theme,int wallpaper,const cocos2d::Rect &visible) {
    const auto path="interior/front/room"+std::to_string(backdropId(id))+".webp";
    auto shell=Sprite::create(path);
    if (!shell) return;
    shell->setScaleX(shellWidth/shell->getContentSize().width);
    shell->setScaleY(shellHeight/shell->getContentSize().height);
    shell->setPosition(frontWidth/2,shellCenterY);
    if (ice::roomSpecs[id].theme!=theme) {
        const Color3B finishes[]={{255,241,219},{255,253,244},{182,151,132},{240,241,237},{220,237,216}};
        shell->setColor(finishes[theme]);
    }
    parent->addChild(shell,-1);
    paper::install(parent,backdropId(id),wallpaper,visible);
}
Node *planBackground(Node *lounge,Size size) {
    // Work at one fifth resolution. Extra pixels around the viewport keep
    // the two blur passes from sampling a dark border at the screen edges.
    constexpr int pad=4, step=5;
    const int w=int(std::ceil(size.width/step))+2*pad;
    const int h=int(std::ceil(size.height/step))+2*pad;
    auto room=RenderTexture::create(w,h,Texture2D::PixelFormat::RGBA8888,GL_DEPTH24_STENCIL8);
    auto horizontal=RenderTexture::create(w,h);
    auto result=RenderTexture::create(w,h);
    if (!room || !horizontal || !result) return LayerColor::create(Color4B(96,96,96,255));

    auto source=Node::create();
    source->addChild(lounge);
    source->setScale(1.f/step);
    source->setPosition(pad,pad);
    // The room uses stencil masks around the wallpaper and fixtures.
    room->beginWithClear(.5f,.5f,.5f,1,1,0);
    source->visit();
    room->end();

    // Separable Gaussian using the built-in sprite shaders. The weights
    // sum to 255. Convert to grey and soften contrast in the last pass.
    auto blur=[&](RenderTexture *input,RenderTexture *output,bool vertical) {
        const GLubyte weights[]={6,16,31,47,55,47,31,16,6};
        const float base=vertical?.08f:0.f;
        output->beginWithClear(base,base,base,1);
        for(int i=-pad;i<=pad;++i) {
            auto sample=Sprite::createWithTexture(input->getSprite()->getTexture());
            sample->setFlippedY(true);
            sample->setPosition(w*.5f+(vertical?0:i),h*.5f+(vertical?i:0));
            sample->setBlendFunc({GL_ONE,GL_ONE});
            sample->setOpacityModifyRGB(true);
            sample->setOpacity(weights[i+pad]);
            if (vertical) {
                sample->setGLProgramState(GLProgramState::getOrCreateWithGLProgramName(
                    GLProgram::SHADER_NAME_POSITION_GRAYSCALE));
                sample->setColor(Color3B(172,172,172));
            }
            sample->visit();
        }
        output->end();
    };
    blur(room,horizontal,false);
    blur(horizontal,result,true);
    result->getSprite()->setScale(step);
    result->setPosition(size.width*.5f,size.height*.5f);
    return result;
}

void wallpaperSample(Node *parent,int pattern,Rect box) {
    auto drawing=DrawNode::create();
    drawing->setPosition(box.origin);
    paper::pattern(drawing,pattern,box.size.width,box.size.height);
    parent->addChild(drawing);
}

Node *frontPiece(Node *parent,const ice::PlacedItem &p,int id,bool selected,bool valid) {
    const auto &asset=ice::furnishings[p.kind];
    const bool rug=asset.placement=='r';
    const auto world=ice::roomPosition(p,id);
    const auto point=frontProject(world,id);
    auto node=Node::create();
    const int depth=rug?1:1000-int(std::round(100*world.y));
    // Keep rugs on the floor even during a shop preview or drag.
    parent->addChild(node,selected && !rug?10000:depth);
    node->setPosition(point.x,point.y);
    // Keep pieces from old saves reachable with the popup's Next control,
    // even when their anchors lie behind the cutaway or outside the frame.
    if (!selected && (!point.visible || (p.onWall() && ice::wallSide(p)==ice::South))) return node;
    auto facing=pose(p);
    const int modelId=frontModel(p.kind);
    Sprite *sprite=nullptr;
    const float unit=point.unit*p.scale/100.f;
    if (modelId>=0 && modelId<=ice::Hearth) {
        const int facingIndex=facing.mirrored?(4-facing.rotation())%4:facing.rotation();
        const bool luxe=p.style==ice::luxeStyle;
        const auto &tile=luxe?luxeTiles[ice::luxeIndex(p.kind)][facingIndex]:frontTiles[modelId][facingIndex];
        sprite=luxe?luxeSprite(tile):frontSprite(modelId,tile);
        if (!sprite) return node;
        const float sx=unit/tile.pixelsPerMetre;
        // Floor mats recede faster in the foreground than upright furniture.
        const float sy=sx*(rug?std::max(.75f,std::min(2.2f,(horizon-point.y)/(.31f*frontHeight))):1.f);
        sprite->setScaleX(sx);sprite->setScaleY(sy);
        sprite->setPosition((facing.mirrored?-tile.dx:tile.dx)*sx,tile.dy*sy);
    } else {
        // Imported catalogs have no frontal render. Preserve their custom image.
        Vec2 offset;float pixels;
        sprite=model(p.kind,p.style,offset,pixels);
        if (!sprite) return node;
        sprite->setScale(unit*tileMetres/pixels);
        sprite->setRotation(facing.rotation()*90.f);
        sprite->setPosition(0,sprite->getBoundingBox().size.height*.5f);
    }
    sprite->setFlippedX(facing.mirrored);
    sprite->setName("model");
    sprite->setColor(valid?frontColor(p.kind,p.style):Color3B(255,150,137));
    if (selected && !inFront(p,id)) {
        const auto box=sprite->getBoundingBox();
        const float mx=std::min(frontWidth/2,box.size.width/2+10);
        const float my=std::min(frontHeight/2,box.size.height/2+10);
        node->setPosition(std::max(mx,std::min(frontWidth-mx,point.x+box.getMidX()))-box.getMidX(),
                          std::max(my,std::min(frontHeight-my,point.y+box.getMidY()))-box.getMidY());
        sprite->setOpacity(180);
    }
    if (!p.onWall()) {
        auto f=ice::footprint(p);
        float w=f.width*point.unit*1.55f;
        float h=f.depth*point.unit*.59f;
        auto shadow=surface(node,"round.png",{-w/2,-h/2,w,h});
        if (shadow) shadow->setOpacity(rug?70:173);
        if(p.kind==ice::Brass || p.kind==ice::Nightstand || p.kind==ice::Lamp)
            surface(node,"glow.png",{-unit*.67f,(f.height*.87f)*point.unit-unit*.67f,
                                      unit*1.34f,unit*1.34f},1);
    }
    if (selected) selection(node,sprite,valid);
    node->addChild(sprite,2);
    return node;
}

int roomAt(Vec2 point,int foreground) {
    auto inside=[point](int id) {
        auto q=(point-planPoint(0,0,id))/metre;
        return ice::insideFloor(ice::roomSpecs[id],q.x,q.y);
    };
    if (inside(foreground)) return foreground;
    for(int i=ice::houseRoomCount-1;i>=0;--i) if(inside(i)) return i;
    return -1;
}
void thumbnail(Node *parent,int kind,int style,Rect box) {
    if(kind<0 || kind>=ice::decorSlots) return;
    float pixels;Vec2 offset;
    const int id=frontModel(kind);
    const bool catalog=style!=ice::luxeStyle && id>=0 && id<=ice::Hearth;
    auto sprite=style==ice::luxeStyle?luxeSprite(luxeTiles[ice::luxeIndex(kind)][0]):catalog?
        Sprite::create("interior/front/catalog.webp",Rect((id%8)*192,(id/8)*160,192,160)):
        model(kind,style,offset,pixels);
    if (!sprite) return;
    sprite->setColor(frontColor(kind,style));
    auto size=sprite->getContentSize();
    if(catalog) {
        const auto &tile=frontTiles[id][0];
        const float factor=std::min(184.f/tile.width,152.f/tile.height);
        size=Size(tile.width*factor,tile.height*factor);
    }
    sprite->setScale(std::min(box.size.width/size.width,box.size.height/size.height));
    sprite->setPosition(box.getMidX(),box.getMidY());
    parent->addChild(sprite);
}
void planPiece(Node *parent,const ice::PlacedItem &p,int id) {
    auto node=Node::create();
    parent->addChild(node,depth(p));
    node->setPosition(position(p,id));
    auto facing=pose(p);
    Vec2 center;
    float pixels;
    auto sprite=model(p.kind,p.style,center,pixels);
    if (!sprite) return;
    sprite->setColor(finishColor(p.kind,p.style));
    const float scale=metre*tileMetres/pixels*p.scale/100.f;
    if (facing.mirrored) center.x=-center.x;
    for (int i=0;i<facing.rotation();++i) center={center.y,-center.x};
    sprite->setFlippedX(facing.mirrored);
    sprite->setRotation(90.f*facing.rotation());
    sprite->setName("model");sprite->setPosition(center*scale);sprite->setScale(scale);
    node->addChild(sprite,2);
    const auto f=ice::footprint(p);
    if (!p.onWall()) {
        const float size=ice::furnishings[p.kind].placement=='r'?1.39f:1.59f;
        float w=f.width*metre*size,h=f.depth*metre*size;
        bool round=p.kind==ice::Bath || p.kind==ice::OakTable || p.kind==ice::OakChair ||
                   p.kind==ice::Travertine || p.kind==ice::Brass || p.kind==ice::Olive || p.kind==ice::Toilet;
        auto shadow=surface(node,round?"round.png":"contact.png",{-w/2+4,-h/2-6,w,h});
        if(shadow) shadow->setOpacity(size<1.4f?88:180);
        if(p.kind==ice::Brass || p.kind==ice::Nightstand || p.kind==ice::Lamp)
            surface(node,"glow.png",{-110,-110,220,220},1);
    }
}
}
