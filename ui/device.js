// Device frames for the viewer. Sizes are in points, drawn upright. Turning a device swaps its axes.
const devices={
 Phone:{w:402,h:874,r:56,bezel:13,safe:59,island:[138,14,126,37]},
 Tablet:{w:834,h:1194,r:24,bezel:34},
 Desktop:{w:1440,h:900,r:10,bezel:20,base:46}
}
function deviceShape(name,flat){
 const d=devices[name],b=d.bezel,edge=name==='Desktop'?0:4 // edge leaves room for the side buttons
 const turn=flat&&!d.base,[sw,sh]=turn?[d.h,d.w]:[d.w,d.h]
 const side=d.base?150:0,W=sw+2*(b+edge)+2*side,H=sh+2*(b+edge)+(d.base||0)
 const i=d.island,island=i&&(turn?[i[1],d.w-i[0]-i[2],i[3],i[2]]:i) // a turned phone has its top on the left
 return {...d,name,turn,edge,W,H,sw,sh,x:b+edge+side,y:b+edge,island}
}
// A landscape file turns a phone or tablet on its side. The Rotate button flips that choice.
const landscape=size=>!!size&&size.w>size.h
// An iPhone screenshot already has the status bar. Any other image starts below the island, so nothing is covered.
const fromPhone=size=>!!size&&size.w>=1080&&size.h/size.w>2.05
const metal=id=>h('linearGradient',{id,x1:0,y1:0,x2:1,y2:1},
 [[0,'#8d8d92'],[.18,'#4b4b50'],[.5,'#2c2c30'],[.82,'#55555a'],[1,'#98989d']].map(([offset,stopColor])=>h('stop',{key:offset,offset,stopColor})))
function Hardware({shape:s}){
 const {W,H,edge:e,bezel:b,r}=s,box=(i,rx,props)=>h('rect',{x:e+i,y:e+i,width:W-2*(e+i),height:H-2*(e+i),rx,...props})
 if(s.base){
  const x=s.x-b,w=s.sw+2*b,lid=s.sh+2*b
  return h('svg',{viewBox:`0 0 ${W} ${H}`,'aria-hidden':true},
   h('defs',null,metal('metal'),h('linearGradient',{id:'deck',x1:0,y1:0,x2:0,y2:1},h('stop',{offset:0,stopColor:'#75757a'}),h('stop',{offset:.2,stopColor:'#46464a'}),h('stop',{offset:1,stopColor:'#161618'}))),
   h('path',{d:`M${x} ${lid}V30a30 30 0 0 1 30-30h${w-60}a30 30 0 0 1 30 30V${lid}Z`,fill:'url(#metal)'}),
   h('path',{d:`M${x+3} ${lid}V30a27 27 0 0 1 27-27h${w-60}a27 27 0 0 1 27 27V${lid}Z`,fill:'#050506'}),
   h('circle',{cx:W/2,cy:b/2+2,r:3,fill:'#1b2233'}),
   h('path',{d:`M0 ${lid}h${W}v10q0 ${s.base-10} -70 ${s.base-10}h${140-W}q-70 0 -70 ${10-s.base}Z`,fill:'url(#deck)'}),
   h('path',{d:`M${W/2-120} ${lid}h240q0 15 -18 15h-204q-18 0 -18 -15Z`,fill:'#1a1a1c'}))
 }
 // Buttons sit on the long edges. Upright: volume on the left, power on the right.
 const keys=s.name==='Phone'?[[0,168,34],[0,232,64],[0,312,64],[1,252,104]]:[[1,92,52],[1,154,52]]
 return h('svg',{viewBox:`0 0 ${W} ${H}`,'aria-hidden':true},h('defs',null,metal('metal')),
  keys.map(([far,at,size])=>h('rect',{key:far+'-'+at,fill:'#5d5d62',rx:2,
   ...(s.turn?{x:at,y:far?0:H-8,width:size,height:8}:{x:far?W-8:0,y:at,width:8,height:size})})),
  box(0,r+b,{fill:'url(#metal)'}),box(2.5,r+b-2.5,{fill:'#1c1c1f'}),box(4,r+b-4,{fill:'#030303'}),
  s.name==='Tablet'&&h('circle',{cx:s.turn?e+b/2+2:W/2,cy:s.turn?H/2:e+b/2+2,r:5,fill:'#161c2b'}))
}
function Island({shape:s}){
 const [x,y,w,hh]=s.island,r=Math.min(w,hh)/2,[cx,cy]=s.turn?[x+w/2,y+r]:[x+w-r,y+hh/2]
 return h('svg',{className:'island',viewBox:`0 0 ${s.sw} ${s.sh}`,'aria-hidden':true},
  h('rect',{x,y,width:w,height:hh,rx:r,fill:'#000'}),h('circle',{cx,cy,r:7,fill:'#0b0f1a'}),h('circle',{cx,cy,r:3.2,fill:'#1d2c52'}))
}
function Device({shape:s,size,src,name,onLoad,screen}){
 const pct=(n,of)=>100*n/of+'%',safe=s.safe&&!s.turn&&!fromPhone(size)
 return h('div',{className:'device',style:{'--ratio':s.W/s.H}},h(Hardware,{shape:s}),
  h('div',{ref:screen,className:'deviceScreen',style:{left:pct(s.x,s.W),top:pct(s.y,s.H),width:pct(s.sw,s.W),height:pct(s.sh,s.H),borderRadius:pct(s.r,s.sw)+' / '+pct(s.r,s.sh)}},
   src&&h(F,null,safe&&h('div',{className:'safeArea',style:{height:pct(s.safe,s.sh),'--top':'url("'+src+'")'}}),
    h('div',{className:'devicePage'},h('img',{src,alt:name,draggable:false,onLoad})))),
  s.island&&h('div',{className:'deviceScreen over',style:{left:pct(s.x,s.W),top:pct(s.y,s.H),width:pct(s.sw,s.W),height:pct(s.sh,s.H)}},h(Island,{shape:s})))
}
