function Viewer({asset,back,jobs,hidden,dialog,remove,items,device,setDevice}){
 const [speed,speedTo]=state(1)
 const at=items.findIndex(m=>m.id===asset.id)
 function adjacent(delta){if(at>=0&&items[at+delta])run('present',{id:items[at+delta].id})}
 const [clock,setClock]=state({time:0,duration:0,playing:false}),[zoom,Z]=state(0),[volume,V]=state(1),[loop,L]=state(false),[details,show]=state(false),[timeline,set]=state(null),[speech,words]=state('')
 const [size,setSize]=state(null),[turned,turn]=state(false)
 const holder=ref(null),screen=ref(null),progress=ref(null),currentClock=ref(clock)
 currentClock.current=clock
 const image=asset.kind==='image',video=asset.kind==='video'
 const shape=(image||video)&&device!=='Original'?deviceShape(device,landscape(size)!==turned):null
 const act=(action,params={})=>run('present',{action,...params})
 const measure=e=>setSize({w:e.target.naturalWidth,h:e.target.naturalHeight})
 const jump=time=>act('seek',{time})
 const getTimeline=()=>run('inspect',{id:asset.id,mode:'timeline',limit:200},d=>{set(d);show(true)})
 function scan(mode){run('inspect',{mode,id:asset.id},j=>{progress.current=j.id;notify(mode==='index'?'Scanning frames and sound':'Transcribing on this Mac')})}
 effect(()=>{
  function recv({detail:m}){
   if(m.playback?.id===asset.id){
    setClock(m.playback)
    if(m.playback.width)setSize(old=>old?.w===m.playback.width&&old.h===m.playback.height?old:{w:m.playback.width,h:m.playback.height})
   }
   if(m.job?.id===progress.current&&m.job?.state==='ready'){
    if(m.job.speech){words(m.job.speech.map(t=>t.word).join(' ')||'No words recognized.');show(true)}
    else getTimeline()
   }
  }
  window.addEventListener('mars',recv)
  return ()=>window.removeEventListener('mars',recv)
 },[asset.id])
 layout(()=>{
  if(!video||hidden)return
  // Video is a native layer above this page, so the host rounds its corners and redraws the island.
  const box=shape?screen.current:holder.current
  function sync(){
   const r=box.getBoundingClientRect(),k=shape?r.width/shape.sw:0
   post('videoRect',{x:r.x,y:r.y,w:r.width,h:r.height,radius:k*(shape?.r||0),island:(shape?.island||[]).map(n=>n*k)})
  }
  const observer=new ResizeObserver(sync);observer.observe(box);observer.observe(holder.current);sync()
  window.addEventListener('resize',sync)
  return ()=>{observer.disconnect();window.removeEventListener('resize',sync);post('videoRect',{})}
 },[video,asset.id,hidden,details,device,shape?.turn])
 effect(()=>{
  const onKey=e=>{
   if(hidden||e.target.closest('button,input,[role=slider]'))return
   if(e.key==='Escape')back()
   if(['Backspace','Delete'].includes(e.key))remove([asset])
   if(e.key==='1'&&image&&!shape)Z(1)
   if(e.key===' '&&!image){e.preventDefault();act(currentClock.current.playing?'pause':'play')}
   if(image&&['ArrowLeft','ArrowRight'].includes(e.key))adjacent(e.key==='ArrowLeft'?-1:1)
   if(!image&&['ArrowLeft','ArrowRight'].includes(e.key))jump(currentClock.current.time+(e.key==='ArrowLeft'?-5:5))
  }
  window.addEventListener('keydown',onKey);return ()=>window.removeEventListener('keydown',onKey)
 },[hidden,asset.id,image,items,back])
 const busy=jobs.some(j=>['index','speech'].includes(j.kind))
 const values=timeline?.audio?.levels?.slice(0,48).map(n=>Math.min(1,n*5))
 return h('div',{className:'viewer'},
 h('div',{className:'row tools'},ib('Return to library','prev',back),h(MediaName,{text:asset.name}),h('span',{className:'grow'}),
 at>0&&ib('Previous file','prev',()=>adjacent(-1)),at>=0&&at+1<items.length&&ib('Next file','next',()=>adjacent(1)),
 ib('Copy file','copy',()=>run('copy',{id:asset.id},()=>notify('File copied'))),ib('Reveal file','folder',()=>run('library',{action:'reveal',id:asset.id})),ib('Delete file','trash',()=>remove([asset]))),
 h('div',{className:'stageWrap'},
 h('div',{ref:holder,className:'stage '+(shape?'framed':zoom?'zoomed':'')},shape?h(Device,{shape,size,screen,name:asset.name,src:image?'mars-file://original/'+asset.id:null,onLoad:measure}):image?h('img',{src:'mars-file://original/'+asset.id,alt:asset.name,draggable:false,
  onLoad:e=>{measure(e);if(zoom)e.target.style.width=e.target.naturalWidth*zoom/window.devicePixelRatio+'px'},
  onDoubleClick:()=>Z(zoom?0:1),style:zoom?{width:(holder.current?.querySelector('img')?.naturalWidth||1)*zoom/window.devicePixelRatio+'px'}:{}}):
  !video?h('div',{className:'audioStage'},values?.length?h(Matrix,{values,size:6}):motif(),h('h2',null,asset.name)):null),
 details&&h('div',{className:'rail'},h('div',{className:'row between'},h('h2',null,'Evidence'),ib('Hide evidence','close',()=>show(false))),
 h(Scroll,null,h('p',null,speech),
 timeline&&h(F,null,h('small',null,timeline.frames+' frames · '+Math.round(timeline.audio?.seconds||0)+' s audio'),
  h('p',{className:'note'},timeline.method),
  timeline.ocr?.map((s,i)=>h('button',{className:'event',key:i,onClick:()=>jump(s.t)},h('code',null,s.t.toFixed(3)+'s'),s.text)),
  h('h2',null,'Picture changes'),timeline.events.map((s,i)=>h('button',{className:'event',key:i,onClick:()=>jump(s.t)},h('code',null,s.t.toFixed(3)+'s'),'Change '+s.score.toFixed(3))),
  h('h2',null,'Audio onsets'),timeline.audio?.onsets?.map((s,i)=>h('button',{className:'event',key:i,onClick:()=>jump(s.t)},h('code',null,s.t.toFixed(3)+'s'),'RMS '+s.rms.toFixed(3))))))),
 clock.error&&h('p',{className:'bad'},clock.error),
 h('div',{className:'transport'},(image||video)&&h('div',{className:'viewBar'},h(Segments,{items:['Original',...Object.keys(devices)],value:device,change:setDevice,label:'Preview on a device'}),
  shape&&!shape.base&&btn('Rotate',()=>turn(!turned),'rotate')),
 image?h('div',{className:'row center wrap'},...(shape?[]:['Fit','1:1','2×','4×'].map((s,i)=>btn(s,()=>Z([0,1,2,4][i]),null,'',{'aria-pressed':zoom===[0,1,2,4][i]}))),
 btn('Read Text',()=>run('inspect',{mode:'frame',id:asset.id},d=>{words(d.text||'No text detected.');show(true)}))):
 h(F,null,h('div',{className:'row'},h('code',null,formatTime(clock.time)),h(Slider,{max:clock.duration,value:clock.time,label:'Playback time',format:formatTime,change:jump}),h('code',null,formatTime(clock.duration))),
 h('div',{className:'row center wrap'},
 video&&ib('Previous frame','prev',()=>act('step',{delta:-1})),
 ib(clock.playing?'Pause':'Play',clock.playing?'pause':'play',()=>act(clock.playing?'pause':'play')),
 video&&ib('Next frame','next',()=>act('step',{delta:1})),
 btn(speed+'×',()=>{const n=({1:1.5,1.5:2,2:.25,.25:.5,.5:1})[speed];speedTo(n);act('rate',{rate:n})},null,'',{'aria-label':'Playback speed '+speed}),
 ib('Loop','loop',()=>{act('loop',{loop:!loop});L(!loop)},{'aria-pressed':loop}),
 h('div',{className:'volume row'},icon('sound'),h(Slider,{label:'Volume',value:volume,max:1,step:.05,format:n=>Math.round(n*100)+'%',change:v=>{V(v);act('volume',{volume:v})}})),
 btn('Index',()=>scan('index'),null,'',{disabled:busy}),btn('Speech',()=>dialog({heading:'On-device speech',text:'macOS may ask for Speech Recognition access to transcribe this file locally.',action:'Transcribe',fn:()=>scan('speech')}),null,'',{disabled:busy}),
 timeline&&ib('Review evidence','menu',()=>show(!details)))) ))
}
