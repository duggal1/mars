// Both images share one pixel origin. A resize adds space rather than stretching either side.
function comparisonArea(images,bounds){
 const w=Math.max(...images.map(m=>m.width)),h=Math.max(...images.map(m=>m.height))
 if(!bounds)return {x:0,y:0,w,h}
 const pad=Math.max(32,Math.ceil(Math.max(bounds.width,bounds.height)*.12))
 const x=Math.max(0,bounds.x-pad),y=Math.max(0,bounds.y-pad)
 return {x,y,w:Math.min(w,bounds.x+bounds.width+pad)-x,h:Math.min(h,bounds.y+bounds.height+pad)-y}
}
function Wipe({value,change}){
 const move=e=>{
  const r=e.currentTarget.getBoundingClientRect()
  if(r.width)change(Math.min(100,Math.max(0,100*(e.clientX-r.left)/r.width)))
 }
 return h('div',{className:'wipe',role:'slider',tabIndex:0,'aria-label':'Before and after',
  'aria-valuemin':0,'aria-valuemax':100,'aria-valuenow':Math.round(value),
  'aria-valuetext':Math.round(value)+'% before, '+Math.round(100-value)+'% after',
  onPointerDown:e=>{if(e.button!==0)return;e.currentTarget.setPointerCapture(e.pointerId);move(e)},
  onPointerMove:e=>{if(e.currentTarget.hasPointerCapture(e.pointerId))move(e)},
  onKeyDown:e=>{
   const step=e.shiftKey?10:1
   const next={Home:0,End:100,ArrowRight:value+step,ArrowLeft:value-step,ArrowUp:value+step,ArrowDown:value-step}[e.key]
   if(next!=null){e.preventDefault();change(Math.min(100,Math.max(0,next)))}
  }},
  h('span',{className:'wipeLine',style:{left:value+'%'}},
   h('span',{className:'grip',style:{left:'clamp(calc(18px - var(--cut)), 0px, calc(var(--span) - var(--cut) - 18px))'}},icon('prev'),icon('next'))))
}
function ComparisonStage({images,diff,mode,focus,failed}){
 const area=ref(null),[box,resize]=state({w:0,h:0}),[value,change]=state(50)
 layout(()=>{
  const node=area.current
  const observer=new ResizeObserver(()=>resize({w:node.clientWidth,h:node.clientHeight}))
  observer.observe(node)
  return ()=>observer.disconnect()
 },[])
 const frame=comparisonArea(images,focus?diff.bounds:null)
 const scale=Math.min(box.w/frame.w,box.h/frame.h)
 const width=scale*frame.w,height=scale*frame.h
 const split=mode==='Wipe'
 return h('div',{className:'compareArea',ref:area},
  h('div',{className:'compareFrame'+(split?'':' difference'),style:{width,height,'--span':width+'px','--cut':value*width/100+'px'}},
   images.map((m,i)=>h('div',{key:m.id,className:'exposure',style:split&&i?{clipPath:'inset(0 0 0 '+value+'%)'}:{}},
    h('img',{src:'mars-file://original/'+m.id,alt:(i?'After, ':'Before, ')+m.name,draggable:false,onError:failed,
     style:{width:m.width*scale,height:m.height*scale,left:-frame.x*scale,top:-frame.y*scale}}))),
   split&&h(Wipe,{value,change})))
}
function Comparison({pair,close,blocked}){
 const [data,update]=state(pair.diff?pair:null),[error,fail]=state(''),[mode,choose]=state('Wipe')
 const [focus,zoom]=state(false),[busy,save]=state(false),[attempt,retry]=state(0)
 const panel=ref(null)
 layout(()=>{panel.current.focus()},[])
 effect(()=>{
  if(pair.diff)return
  let active=true
  call('compare',{ids:pair.ids}).then(result=>{if(active)update(result)}).catch(e=>{if(active)fail(e.message)})
  return ()=>{active=false}
 },[pair,attempt])
 effect(()=>{
  const escape=e=>{if(!blocked&&e.key==='Escape')close()}
  window.addEventListener('keydown',escape)
  return ()=>window.removeEventListener('keydown',escape)
 },[blocked,close])
 const diff=data?.diff,images=data?.items
 const label=!diff?'Comparing images':diff.resized?'Image size changed':!diff.changed?'No changes':
  diff.pixels.toLocaleString()+(diff.pixels===1?' pixel changed':' pixels changed')
 const exportDiff=async()=>{
  save(true)
  try{
   await call('compose',{ids:images.map(m=>m.id),mode:'diff',show:false})
   notify('Difference saved to Library')
  }catch(e){report(e)}finally{save(false)}
 }
 return h('section',{ref:panel,tabIndex:-1,className:'comparison','aria-label':'Compare screenshots'},
  h('div',{className:'compareTop row'},ib('Back to library','prev',close),
   h('h2',null,'Compare'),h('span',{className:'grow'}),
   data&&!error&&btn(busy?'Saving…':'Save diff',exportDiff,'download','btn-lit',{disabled:busy})),
  error?h(Empty,{text:error,action:btn('Try again',()=>{fail('');retry(n=>n+1)},'loop')}):
  !data?h('div',{className:'empty',role:'status'},h(Matrix,{live:true}),'Comparing images…'):
  h(F,null,
   h('div',{className:'compareNames'},images.map((m,i)=>h('div',{className:'row',key:m.id},
    h('span',null,i?'After':'Before'),h(MediaName,{text:m.name}),h('small',null,m.width+' × '+m.height)))),
   h(ComparisonStage,{images,diff,mode,focus,failed:()=>fail('Image unavailable. Check the original file and try again.')}),
   h('div',{className:'compareBar'},
    h('div',{className:'compareStat',role:'status'},label,diff.bounds&&!diff.resized&&h('small',null,diff.bounds.width+' × '+diff.bounds.height+' px region')),
    h(Segments,{items:['Wipe','Difference'],value:mode,change:choose}),
    diff.changed&&!diff.resized?h('div',{className:'compareFocus'},btn(focus?'Full image':'Focus change',()=>zoom(!focus),focus?'move':'zoom','',{'aria-pressed':focus})):h('span',null))))
}
