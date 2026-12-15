// Run with Node and @napi-rs/canvas. Materials are generated in linear floor coordinates.
const { createCanvas } = require('@napi-rs/canvas')
const fs = require('node:fs')
const root = __dirname + '/../../Resources/interior/portrait/'
fs.mkdirSync(root, {recursive:true})
const clamp = x => Math.min(1, Math.max(0,x))
function bake(name, n, sample) {
  const c = createCanvas(n,n), ctx = c.getContext('2d')
  const im = ctx.createImageData(n,n)
  for(let j=0,k=0;j<n;++j) for(let i=0;i<n;++i) {
    const v = sample(i/n,j/n)
    im.data[k++] = v[0]
    im.data[k++] = v[1]
    im.data[k++] = v[2]
    im.data[k++] = v[3] ?? 255
  }
  ctx.putImageData(im,0,0)
  fs.writeFileSync(root + name, name.endsWith('png') ? c.toBuffer('image/png') : c.toBuffer('image/webp',92))
}
function hash(i,j) {
  let v = Math.imul(i, 374761393) + Math.imul(j, 668265263)
  v = Math.imul(v^(v>>>13),1274126177)
  return ((v^(v>>>16))>>>0)/4294967296
}
const mix = (a,b,t) => a+t*(b-a)
const smooth = t => t*t*(3-2*t)
function noise(x,y) {
  const i=Math.floor(x), j=Math.floor(y), u=smooth(x-i), v=smooth(y-j)
  return mix(mix(hash(i,j),hash(i+1,j),u),mix(hash(i,j+1),hash(i+1,j+1),u),v)
}
bake('oak.webp',1024,(x,y) => {
  // Each 6:1 stave belongs to one of two interlocking diagonal courses.
  let a=30*(x+y), b=30*(x-y)
  const i=Math.floor(a), j=Math.floor(b), t=(i-j+120)%12
  const h=t<6
  let u=h?a-i+t:b-j+11-t, v=h?b-j:a-i
  const id=h?hash(i-t,j):hash(i,j+t-11)
  const edge = Math.min(u,6-u,v,1-v)
  const grain = v+id*301+.11*noise(u*.65,id*209)+.02*Math.sin(3*u)
  const tone = .78+id*.105+.05*noise(u,grain*7)+.08*noise(u*.8,grain*22)
    +.075*noise(u*2,grain*69)+.045*noise(1300*x,1300*y)
    -.19*clamp(1-edge*27)+.06*clamp(1-Math.abs(edge-.05)*27)
  return [239*tone,213*tone,177*tone+id*7]
})
bake('stone.webp',1024,(x,y) => {
  let t=0
  for(let f=3;f<1100;f*=2) t+=(noise(x*f,y*f*.72)-.5)*Math.pow(3/f,.66)
  const veins = Math.abs(Math.sin(12*y-6*x+t*3))
  const light = .96+t*.091-.065*clamp(1-veins*12)-.083*clamp(1-veins*100)+.033*hash(x*1024,y*1024)
  return [244*light,239*light,232*light]
})
bake('contact.png',192,(x,y) => {
  let a=Math.max(Math.abs(x-.5)-.269,0), b=Math.max(Math.abs(y-.5)-.269,0)
  return [45,26,17,192*clamp(1-Math.hypot(a,b)*4.35)**2]
})
bake('round.png',192,(x,y) => {
  const d=Math.hypot(x-.5,y-.5)
  return [45,26,17,201*clamp((.5-d)/.24)**2]
})
bake('edge.png',256,(x,y) => {
  const k=Math.min(x,1-x,y,1-y)
  return [48,25,15,152*Math.exp(-k*34)+43*Math.exp(-k*7)]
})
bake('glow.png',128,(x,y) => [255,220,136,150*clamp(1-Math.hypot(x-.5,y-.5)*2)**2])
bake('sun.png',384,(x,y) => {
  const dx=x-.14*y
  const v = dx/.86*3
  const mullion = clamp((Math.abs(v-Math.round(v))-.019)*46)
  return [255,247,203,clamp(1-y)**.88*(27+106*mullion)*clamp(Math.min(dx,.86-dx)*35)]
})
