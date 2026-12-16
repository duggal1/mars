const kinds={Images:'image',Video:'video',Audio:'audio'}
const panes={Library:'All local media',Agents:'Codex and Claude Code'}
function App(){
 const [view,setView]=state('Agents'),[items,setItems]=state([]),[batch,setBatch]=state(null),[query,search]=state(''),[selected,select]=state(null)
 const [drawer,open]=state(false),[notice,setNotice]=state(null),[paused,pause]=state(false),[modal,dialog]=state(null),[clientsState,status]=state({}),[jobs,setJobs]=state([]),[version,refresh]=state(0),[limit,size]=state(60),[filter,filterBy]=state('All')
 const [pair,compare]=state(null),[picking,setPicking]=state(false),[device,setDevice]=state('Original')
 const first=ref(true),active=jobs.filter(j=>j.state==='running'),recording=active.find(j=>['capture','record'].includes(j.kind))
 function go(p){
  if(selected)post('present',{action:'pause'})
  compare(null);select(null);setBatch(null);setPicking(false);search('');filterBy('All');size(60);setView(p);open(false)
 }
 function agents(){run('connect',{},d=>{status(d);if(first.current&&Object.values(d).includes('Installed'))setView('Library');first.current=false})}
 effect(()=>{
  const handle=({detail:m})=>{
   if(m.refresh)refresh(n=>n+1)
   if(m.renamed){
    const fresh=new Map(m.renamed.map(x=>[x.id,x])),swap=list=>list.map(x=>fresh.get(x.id)||x)
    setItems(swap);setBatch(old=>old&&swap(old));select(old=>old&&fresh.get(old.id)||old)
   }
   if(m.deleted){
    const gone=new Set(m.deleted),keep=list=>list.filter(x=>!gone.has(x.id))
    setItems(keep);setBatch(old=>old&&keep(old));select(old=>old&&gone.has(old.id)?null:old)
   }
   if(m.error)notify(m.error,true)
   if(m.notice)notify(m.notice)
   if(m.comparison){first.current=false;select(null);setBatch(null);setView('Library');open(false);compare(m.comparison)}
   if(m.present){compare(null);first.current=false;select(m.present);setView('Library');open(false)}
   if(m.gallery){compare(null);first.current=false;select(null);setBatch(m.gallery);search('');setView('Library')}
   if(m.job){
    setJobs(old=>[m.job,...old.filter(j=>j.id!==m.job.id&&j.state==='running')])
    if(m.job.error)notify(m.job.error,true)
   }
  }
  const onToast=e=>setNotice(e.detail)
  window.addEventListener('mars',handle);window.addEventListener('notice',onToast)
  post('ready');if(bridge)agents()
  return ()=>{window.removeEventListener('mars',handle);window.removeEventListener('notice',onToast)}
 },[])
 effect(()=>{
  if(view!=='Library'||batch||!bridge)return
  let valid=true
  const t=setTimeout(()=>run('library',{query,kind:kinds[filter]||'',limit},d=>{if(valid)setItems(d.items)}),query?160:0)
  return ()=>{valid=false;clearTimeout(t)}
 },[query,filter,limit,version,view,batch])
 effect(()=>{if(notice&&!paused&&!notice.error){const t=setTimeout(()=>setNotice(null),5000);return ()=>clearTimeout(t)}},[notice,paused])
 const importFiles=()=>dialog({heading:'Import media',text:'Choose files in the macOS picker. Mars copies them into Movies/Mars and keeps the originals intact.',action:'Choose Files',fn:()=>run('import')})
 const remove=list=>dialog({heading:list.length===1?'Delete this file?':'Delete '+list.length+' files?',
  text:(list.length===1?list[0].name+' moves':'They move')+' to the Trash and out of the Mars library. You can put files back from the Trash in Finder.',
  action:'Move to Trash',fn:()=>run('delete',{ids:list.map(m=>m.id)},d=>{
   if(d.failed)notify(d.failed+(d.failed===1?' file was':' files were')+' not deleted. '+d.problem,true)
   else notify(d.deleted.length===1?'Moved to the Trash':'Moved '+d.deleted.length+' files to the Trash')
  })})
 // Select All means everything that matches, including files the grid has not loaded yet.
 async function everything(){
  if(batch)return visible
  const all=[]
  for(;;){
   const {items:page}=await call('library',{query,kind:kinds[filter]||'',limit:1000,offset:all.length})
   all.push(...page)
   if(page.length<1000)return all
  }
 }
 const toggle=()=>open(!drawer)
 const windowAction=cmd=>()=>post('window',{cmd})
 const visible=batch?batch.filter(x=>x.name.toLowerCase().includes(query.toLowerCase())):items
 const side=h('aside',{className:drawer?'visible':''},
  h('div',{className:'window row',onMouseDown:e=>{if(e.target===e.currentTarget)windowAction('move')()}},ib('Hide Mars','close',windowAction('close')),ib('Minimize','min',windowAction('min')),ib('Fullscreen','max',windowAction('max'))),
  h('div',{className:'brand'},h(Matrix,{brand:true,size:6})),
  h('nav',null,Object.entries(panes).map(([k,m])=>h('button',{key:k,className:'nav','aria-current':view===k?'page':undefined,onClick:()=>go(k)},
   h(Matrix,{kind:k}),h('span',null,k,h('small',null,m))))),
  h('div',{className:'grow'}),
  active.map(j=>h('div',{className:'row job',key:j.id},active[0]===j&&h(Matrix,{live:true,size:4}),h('span',{className:'grow'},({index:'Indexing',speech:'Transcribing',capture:'Capturing',record:'Recording'})[j.kind]),ib('Stop job','stop',()=>run('job',{action:'stop',id:j.id})))),
  h('div',{className:'asideFoot'},
    btn('Pin Folder to Finder',()=>dialog({heading:'Pin the Mars folder',text:'Mars will select the folder in Finder. Press Control–Command–T to add it to Favorites, or drag the folder to the sidebar.',action:'Show in Finder',fn:()=>run('library',{action:'reveal'})}),'pin','flat'),
    
    btn('Quit Mars',windowAction('quit'),'close','flat')))
 const views={Agents:()=>h(Agents,{status:clientsState,refresh:agents,go}),Timers:()=>h(Timers),Capture:()=>h(Capture,{jobs:active.filter(j=>['capture','record'].includes(j.kind))})}
 const blocked=!!(drawer||modal)
 return h(F,null,drawer&&h('button',{className:'shade','aria-label':'Close navigation',onClick:toggle}),side,
 h('main',null,h(Field),
 h('header',{onMouseDown:e=>{if(!e.target.closest('button'))windowAction('move')()}},
  ib('Show navigation','menu',toggle,{className:'btn round mobile'}),
  h('span',{className:'muted crumb'},'Mars'),h('span',{className:'crumb'},icon('next')),h('span',null,view),
  h('div',{className:'grow'}),recording&&btn('Stop',()=>run('job',{id:recording.id,action:'stop'}),'stop','recording'),
  view==='Library'&&!!visible.length&&!selected&&!pair&&btn('Import Media',importFiles,'add'),
  ib('Fullscreen','max',windowAction('max'))),
 !bridge&&h('div',{className:'offline'},'Preview only. Open Mars.app for local access.'),
 selected?h(Viewer,{key:selected.id,asset:selected,items:visible,jobs:active,back:()=>{select(null);post('present',{action:'pause'})},dialog,remove,device,setDevice,hidden:blocked}):
 view==='Library'?h(F,null,!pair&&h('div',{className:'filters'},batch?btn('All Media',()=>setBatch(null),'prev'):h(Segments,{items:['All','Images','Video','Audio'],value:filter,change:v=>{search('');filterBy(v);size(60)}})),
 h(Gallery,{picking,setPicking,pair,compare,blocked,remove,everything,key:batch?'batch':filter,items:visible,filter:batch?'Capture batch':filter==='All'?'Library':filter,more:!batch&&items.length===limit&&limit<1000?()=>size(Math.min(1000,limit+60)):null,importFiles,query,setQuery:search})):
 h(Scroll,{key:view},views[view]())),
 modal&&h(Modal,{heading:modal.heading,close:()=>dialog(null)},h('p',null,modal.text),h('div',{className:'row end'},btn('Cancel',()=>dialog(null)),btn(modal.action,()=>{dialog(null);modal.fn()},null,'btn-lit'))),
 h('div',{role:'status',className:'notices'},notice&&h('div',{className:'toast glass glass-dense',onMouseEnter:()=>pause(true),onMouseLeave:()=>pause(false),onFocus:()=>pause(true),onBlur:()=>pause(false)},
 h('span',{className:notice.error?'bad':''},notice.text),ib('Dismiss','close',()=>{pause(false);setNotice(null)}))))
}
ReactDOM.createRoot(document.getElementById('mount')).render(h(App))
