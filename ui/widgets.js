const {createElement:h,useState:state,useEffect:effect,useRef:ref,useLayoutEffect:layout,Fragment:F}=React
const symbols={
 close:'M4 4l8 8M12 4l-8 8',min:'M3 8h10',max:'M3 7V3h4M9 13h4V9M3 3l10 10',
 open:'M3 13L13 3M5 3h8v8',plus:'M8 3v10M3 8h10',check:'M2 8l4 4 8-9',
 folder:'M2 4Q2 3 3 3h3l2 2h5q1 0 1 1v6q0 1-1 1H3q-1 0-1-1Z',
 copy:'M6 6h8v8H6zM3 10H2V2h8v1',prev:'M10 3L5 8l5 5',next:'M6 3l5 5-5 5',
 play:'M4 2l10 6-10 6Z',pause:'M4 3h2v10H4zM10 3h2v10h-2z',
 add:'M8 11V2m-4 4 4-4 4 4M2 10v3q0 1 1 1h10q1 0 1-1v-3',
 pin:'M7 3h6v6M13 3L5 11m-3-4v7h7',zoom:'M11 6.5a4.5 4.5 0 1 1-9 0 4.5 4.5 0 0 1 9 0ZM10 10l4 4',
 stop:'M4 4h8v8H4z',menu:'M2 4h12M2 8h12M2 12h12',
 trash:'M2.5 4.5h11M6 4.5V2.5h4v2M4 4.5l.6 9h6.8l.6-9M6.7 7v4M9.3 7v4',
 filter:'M2 4.5h12M4.5 8h7M7 11.5h2',
 rotate:'M13.5 8A5.5 5.5 0 1 1 11.6 3.8M11.8 1.2v2.8H9',
 loop:'M12 5H5a3 3 0 0 0-3 3m8-6 3 3-3 3M4 11h7a3 3 0 0 0 3-3m-8 6-3-3 3-3',
 sound:'M2 6h3l4-3v10l-4-3H2zM12 5Q15 8 12 11',
 safe:'M8 2 2.5 4v3q0 5 5.5 7 5.5-2 5.5-7V4ZM6 8l1.5 1.5L10 6',
 clock:'M14 8a6 6 0 1 1-12 0 6 6 0 1 1 12 0ZM8 4v4l3 1.5',
 compare:'M7 2H3v12h4M9 2h4v12H9M8 1v14',move:'M3 6V3h3m4 0h3v3M3 10v3h3m4 0h3v-3',
 download:'M8 2v9m-4-4 4 4 4-4M2 13h12',terminal:'M2 3l5 5-5 5m6-1h6',record:'M13 8A5 5 0 1 1 3 8a5 5 0 0 1 10 0Z'
}
function icon(id){
 return h('svg',{width:16,height:16,viewBox:'0 0 16 16',fill:['play','pause'].includes(id)?'currentColor':'none',stroke:'currentColor',strokeWidth:1.25,strokeLinecap:'round',strokeLinejoin:'round','aria-hidden':true},h('path',{d:symbols[id]}))
}
const patterns={
 Library:['#####..#####','#...#..#...#','#####..#####','#####..#####','#...#..#...#','#####..#####'],
 Capture:['####....####','#....##....#','....####....','....####....','#....##....#','####....####'],
 Timers:['...######...','..#..#...#..','..#..#...#..','..#...##.#..','..#......#..','...######...'],
 Agents:['..##....##..','.#..#..#..#.','#....##....#','#....##....#','.#..#..#..#.','..##....##..'],
 Mars:['####....####','#...##.....#','....####....','....####....','#...##.....#','####....####'],
 create:['....#....','....#....','..#####..','....#....','....#....']
}
function Matrix({kind='Mars',size=4,live=false,values,brand=false}){
 const el=ref(null)
 layout(()=>{
  const b=brand?bitmap('MARS'):null
  const shape=patterns[kind]||patterns.Mars
  const rows=brand?7:values||live?5:shape.length,cols=brand?b.cols:values?values.length:live?24:shape[0].length
  const unit=dots(el.current,{cols,rows,pitch:size,dot:size===4?2:size===6?3:Math.round(size*.6),fps:18})
  if(live)unit.play(sweep(cols))
  else unit.show(brand?word(b):values?meter(values,5,false):art(shape))
  return ()=>unit.destroy()
 },[kind,size,live,values,brand])
 return h('canvas',{ref:el,...(brand?{role:'img','aria-label':'Mars'}:{'aria-hidden':true})})
}
function Field(){
 const el=ref(null)
 layout(()=>{
  let grid,timer
  function draw(){
   const n=el.current.parentElement,rows=Math.ceil(n.clientHeight*.45/8)
   grid?.destroy();grid=dots(el.current,{cols:Math.ceil(n.clientWidth/8),rows,pitch:8,dot:2,peak:.22,unlit:.02,fps:12})
   grid.show(field(rows))
  }
  draw();const observer=new ResizeObserver(()=>{clearTimeout(timer);timer=setTimeout(draw,150)})
  observer.observe(el.current.parentElement)
  return ()=>{clearTimeout(timer);observer.disconnect();grid?.destroy()}
 },[])
 return h('canvas',{className:'field',ref:el,'aria-hidden':true})
}
function btn(label,fn,glyph,cls='',extra={}){
 return h('button',{type:'button',className:'btn '+cls,onClick:fn,...extra},glyph&&icon(glyph),label)
}
const ib=(label,glyph,onClick,extra={})=>btn(null,onClick,glyph,'round',{'aria-label':label,...extra})
const primary=(label,onClick,disabled=false)=>btn(h(F,null,h(Matrix,{kind:'create',size:5}),label),onClick,null,'btn-lit',{disabled})
function Choice({label,value,onChange,children}){
 return h('button',{className:'choice',role:'checkbox','aria-label':label,'aria-checked':value,onClick:onChange},
  children,h('span',{className:'box'},value&&icon(value==='mixed'?'min':'check')))
}
function Segments({items,value,change,label='Mode'}){
 const i=items.indexOf(value)
 return h('div',{className:'segments',role:'radiogroup','aria-label':label},
  h('span',{className:'runner',style:{width:'calc((100% - 4px) / '+items.length+')',transform:'translateX('+i*100+'%)'}}),
  items.map((item,n)=>h('button',{key:item,role:'radio','aria-checked':i===n,tabIndex:i===n?0:-1,onClick:()=>change(item),onKeyDown:e=>{
    if(!e.key.startsWith('Arrow'))return;e.preventDefault()
    const j=(n+(['ArrowLeft','ArrowUp'].includes(e.key)?-1:1)+items.length)%items.length
    e.currentTarget.parentNode.querySelectorAll('button')[j].focus();change(items[j])
  }},item)))
}
function Slider({value,max,change,label,step=1,format=String}){
 const [hover,setHover]=state(null),[drag,setDrag]=state(null)
 const fraction=e=>{const r=e.currentTarget.getBoundingClientRect();return Math.max(0,Math.min(1,(e.clientX-r.left)/r.width))}
 const pct=Math.min(100,100*(drag??value)/(max||1))+'%'
 const slide=f=>{const next=f*max;setDrag(next);change(next)}
 return h('div',{className:'slider',role:'slider',tabIndex:0,'aria-label':label,'aria-valuemin':0,'aria-valuemax':max,'aria-valuenow':value,'aria-valuetext':format(value),
 onPointerDown:e=>{e.currentTarget.setPointerCapture(e.pointerId);slide(fraction(e))},
 onPointerMove:e=>{const f=fraction(e);setHover(f);if(e.currentTarget.hasPointerCapture(e.pointerId))slide(f)},
 onLostPointerCapture:()=>setDrag(null),
 onPointerLeave:()=>setHover(null),
 onKeyDown:e=>{
 const d=(e.shiftKey?10:1)*step,n={Home:0,End:max,ArrowRight:value+d,ArrowLeft:value-d,ArrowUp:value+d,ArrowDown:value-d}[e.key]
 if(n!=null){e.preventDefault();change(Math.max(0,Math.min(max,n)))}
 }},h('div',{className:'track'},h('div',{className:'level',style:{width:pct}}),h('i',{style:{left:pct}})),
 hover!=null&&h('span',{className:'bubble',style:{left:hover*100+'%'}},format(hover*max)))
}
function Modal({heading,children,close}){
 const el=ref(null)
 layout(()=>{
  const d=el.current,old=document.activeElement
  d.showModal();const detach=lightFollows(d)
  return ()=>{detach();d.close();old?.focus?.()}
 },[])
 return h('dialog',{ref:el,className:'glass glass-dense',onCancel:e=>{e.preventDefault();close()},'aria-label':heading},
  h('div',{className:'row between'},h('h2',null,heading),ib('Close dialog','close',close)),children)
}
function Scroll({children,cls='',onEnd}){
 const r=ref(null),box=ref(null)
 layout(()=>{
  const x=r.current
  const sync=()=>{
   const total=x.scrollHeight,h=x.clientHeight
   box.current.style.height=Math.max(24,h*h/total)+'px'
   box.current.style.transform='translateY('+((h-Math.max(24,h*h/total))*x.scrollTop/(total-h||1))+'px)'
   box.current.hidden=total<=h
  }
  const ro=new ResizeObserver(sync);ro.observe(x);ro.observe(x.firstElementChild);sync()
  x.addEventListener('scroll',sync)
  return ()=>{ro.disconnect();x.removeEventListener('scroll',sync)}
 },[])
 return h('div',{className:'scrollHost'},h('div',{ref:r,className:'scroll '+cls,onScroll:e=>{const x=e.currentTarget;if(x.scrollTop+x.clientHeight>=x.scrollHeight-240)onEnd?.()}},h('div',null,children)),
 h('span',{ref:box,className:'thumb',onPointerDown:e=>{e.currentTarget.setPointerCapture(e.pointerId);e.currentTarget.dataset.y=e.clientY},
 onPointerMove:e=>{if(e.currentTarget.hasPointerCapture(e.pointerId)){r.current.scrollTop+=(e.clientY-Number(e.currentTarget.dataset.y))*r.current.scrollHeight/r.current.clientHeight;e.currentTarget.dataset.y=e.clientY}}}))
}
const formatTime=t=>Math.floor(t/60)+':'+String(Math.floor(t%60)).padStart(2,'0')
const when=n=>new Date(n*1000).toLocaleString(undefined,{month:'short',day:'numeric',hour:'numeric',minute:'2-digit'})
const input=(label,value,set,props={})=>h('label',{className:'input'},label,h('input',{value,onChange:e=>set(e.target.value),...props}))
const motif=(kind='Mars')=>h(Matrix,{kind,size:10})
function Empty({text,action,kind}){
 return h('div',{className:'empty'},motif(kind),h('p',null,text),action)
}
function useGlass(visible=true){
 const el=ref(null)
 layout(()=>{const n=el.current;if(!n)return;const a=liquid(n),b=lightFollows(n);return ()=>{a();b()}},[visible])
 return el
}
function MediaName({text}){
 const [open,set]=state(false),timer=ref(0),span=ref(null)
 function cancel(){clearTimeout(timer.current);set(false)}
 function start(){if(span.current.scrollWidth>span.current.clientWidth)timer.current=setTimeout(()=>set(true),400)}
 effect(()=>()=>clearTimeout(timer.current),[])
 return h('span',{className:'names',tabIndex:0,onMouseEnter:start,onMouseLeave:cancel,onFocus:start,onBlur:cancel,onKeyDown:e=>{if(e.key==='Escape')cancel()}},h('span',{ref:span,className:'ellipsis'},text),open&&h('span',{role:'tooltip',className:'tip glass glass-dense'},text))
}
