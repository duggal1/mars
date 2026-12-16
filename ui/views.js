const clients={codex:'Codex',claude:'Claude Code'}
// The terminal is always enrolled. It has permissions, but nothing to connect or disconnect.
const holders={...clients,terminal:'Terminal'}
const capNames={screen_capture:'Screen capture',screen_recording:'Screen recording',web_capture:'Headless web recording',system_audio:'System audio recording',media_playback:'Media playback',media_library:'Media library access',image_compose:'Image comparison and composition',media_analysis:'Video and audio analysis',timers:'Timers and alarms',reminders:'Apple Reminders',files:'Approved file and workspace access'}
const capKeys=Object.keys(capNames)
function Agents({status,refresh,go}){
 const [selection,set]=state(Object.keys(clients)),[caps,setCaps]=state(capKeys),[forever,setForever]=state(true),[busy,setBusy]=state(false),[result,setResult]=state({}),[review,setReview]=state('')
 const [pol,setPol]=state({clients:{},macos:{}})
 const load=()=>run('policy',{action:'list'},d=>{if(d&&d.clients)setPol(d)})
 effect(()=>{load()},[status])
 const P=c=>(pol.clients||{})[c]||{}
 const label=c=>{const p=P(c);return p.revoked?'Revoked':status[c]==='Installed'&&p.authorized?'Authorized':status[c]==='Installed'?'Needs authorization':'Not connected'}
 const act=async(args,done)=>{try{setPol(await call('policy',args));if(done)notify(done)}catch(e){report(e)}}
 const install=async()=>{
  const remove=review==='remove';setReview('');setBusy(true)
  try{
   const r=await call('connect',{clients:selection,remove,capabilities:caps,permanent:forever});setResult(r);refresh();load()
   if(Object.values(r).every(s=>!s.startsWith('Error')))notify(remove?'Agents disconnected':'Authorized. Restart the selected clients once.')
  }catch(e){report(e)}finally{setBusy(false)}
 }
 const authorized=Object.keys(clients).filter(c=>P(c).authorized||P(c).revoked)
 const listed=Object.keys(holders).filter(c=>P(c).authorized||P(c).revoked)
 return h('div',{className:'setup centerForm'},
  motif('Agents'),h('h1',null,'Connect your agents'),
  h('p',null,'Authorize once. Access stays on across restarts until you revoke it. No prompts, no timeouts.'),
  h('section',{className:'card clientCard'},
    h(Choice,{label:'Select all agents',value:selection.length===1?'mixed':selection.length===2,onChange:()=>set(selection.length===2?[]:Object.keys(clients))},
      h('span',{className:'muted'},'Select All'),h('small',null,selection.length+' of 2')),
    Object.keys(clients).map(key=>h(Choice,{key,label:clients[key],value:selection.includes(key),onChange:()=>set(selection.includes(key)?selection.filter(k=>k!==key):[...selection,key])},
      h('img',{className:'logo',alt:'',src:'vendor/'+key+'.png',onError:e=>{e.target.hidden=true}}),h('span',{className:'grow'},clients[key],h('small',null,key==='codex'?'OpenAI':'Anthropic')),
      h('span',{className:'status '+(label(key)==='Authorized'?'ok':'')},label(key))))),
  h('h2',null,'Capabilities'),
  h('section',{className:'card clientCard'},
    h(Choice,{label:'Select all capabilities',value:caps.length===0?false:caps.length===capKeys.length?true:'mixed',onChange:()=>setCaps(caps.length===capKeys.length?[]:capKeys)},h('span',{className:'muted'},'Select All Capabilities')),
    capKeys.map(k=>h(Choice,{key:k,label:capNames[k],value:caps.includes(k),onChange:()=>setCaps(caps.includes(k)?caps.filter(x=>x!==k):[...caps,k])},h('span',{className:'grow'},capNames[k])))),
  h('section',{className:'card clientCard'},h(Choice,{label:'Remember authorization permanently',value:forever,onChange:()=>setForever(!forever)},h('span',{className:'grow'},'Remember Authorization Permanently',h('small',null,forever?'Survives restarts until you revoke it':'Cleared when Mars quits')))),
  h('div',{className:'row between'},h('span',null,'Screen Recording',h('small',null,pol.macos&&pol.macos.screen?'Allowed by macOS':'macOS asks once. Open Settings, switch Mars on, then reopen Mars.')),
    pol.macos&&pol.macos.screen?h('span',{className:'status ok'},icon('check'),'Allowed'):btn('Open Settings',()=>act({action:'screenSettings'}),'open')),
  Object.entries(result).map(([k,r])=>r.startsWith('Error')&&h('p',{key:k,className:'bad'},clients[k]+' · '+r)),
  h('div',{className:'row between actions'},authorized.length?btn('Revoke All Access',()=>act({action:'revokeAll'},'All access revoked'),'safe','danger'):btn('Open Library',()=>go('Library'),'open'),
    busy?h(Matrix,{live:true}):primary('Authorize & Connect',()=>setReview('setup'),!selection.length||!caps.length)),
  listed.map(c=>h('section',{key:c,className:'card clientCard'},
    h('div',{className:'row between'},h('span',{className:'grow'},holders[c],h('small',null,P(c).revoked?'Access revoked':P(c).lastUsed?'Last used '+new Date(P(c).lastUsed*1000).toLocaleString():'Not used yet')),
      P(c).revoked?btn('Restore Access',()=>act({action:'grant',clients:[c],capabilities:caps,permanent:forever},'Access restored'),null,'btn-lit'):btn('Revoke Access',()=>act({action:'revoke',client:c},'Access revoked'),'safe'),
      clients[c]&&btn('Disconnect Agent',()=>{set([c]);setReview('remove')},null,'danger')),
    !P(c).revoked&&capKeys.map(k=>h(Choice,{key:k,label:capNames[k],value:(P(c).capabilities||[]).includes(k),onChange:()=>{const have=P(c).capabilities||[];act({action:'set',client:c,capabilities:have.includes(k)?have.filter(x=>x!==k):[...have,k],permanent:P(c).permanent})}},h('span',{className:'grow'},capNames[k]))))),
  review&&h(Modal,{heading:review==='remove'?'Disconnect agent':'Authorize & Connect',close:()=>setReview('')},
   h('p',null,selection.map(k=>clients[k]).join(' and ')),
   h('p',null,review==='remove'?'Removes the Mars MCP entry, skill, hooks and stored credential. Your media stays in place.':'Installs the Mars MCP server, skill and hooks, then grants the selected capabilities'+(forever?' permanently.':' until Mars quits.')+' Existing hook settings are backed up first.'),
   h('div',{className:'row end'},btn('Cancel',()=>setReview('')),btn(review==='remove'?'Disconnect':'Authorize & Connect',install,null,'btn-lit'))))
}
function Capture({jobs}){
 const [mode,setMode]=state('Screenshots'),[source,choose]=state(''),[sources,setSources]=state([]),[ask,setAsk]=state(false)
 const [count,setCount]=state('1'),[duration,seconds]=state('4'),[sound,audio]=state(false),[busy,setBusy]=state(false)
 const movie=mode==='Recording'
 const start=async()=>{
  setAsk(false);setBusy(true)
  try{
   if(ask==='sources'){const d=await call('library',{action:'sources'});setSources(d.sources);return}
   const n=Number(movie?duration:count)
   if(!Number.isInteger(n)||n<1||n>(movie?3600:1000))throw Error(movie?'Choose 1 to 3,600 seconds.':'Choose 1 to 1,000 frames.')
   const d=await call(movie?'record':'capture',movie?{seconds:n,source,system_audio:sound}:{count:n,source})
   if(d.partial)notify('Saved '+d.items.length+' of '+d.requested+' requested frames',true)
  }catch(e){report(e)}finally{setBusy(false)}
 }
 return h('div',{className:'centerForm'},motif('Capture'),h('h1',null,'Capture your screen'),h('p',null,'Save native pixels without upscaling.'),
 h(Segments,{items:['Screenshots','Recording'],value:mode,change:setMode}),
 h('section',{className:'card stack'},
  h('div',{className:'row between'},h('div',{className:'grow'},'Source',h('small',null,sources.find(s=>s.id===source)?.name||'Main display')),btn('Choose Source',()=>setAsk('sources'))),
  !!sources.length&&h('div',{className:'sources'},sources.map(s=>h('button',{className:'source',key:s.id,onClick:()=>choose(s.id),'aria-pressed':source===s.id},h('span',{className:'ellipsis'},s.name),source===s.id&&icon('check')))),
  movie?input('Duration in seconds',duration,seconds,{inputMode:'numeric'}):input('Number of frames',count,setCount,{inputMode:'numeric'}),
  movie?h('div',{className:'row between'},'Include System Audio',h('button',{className:'switch',role:'switch','aria-label':'Include system audio','aria-checked':sound,onClick:()=>audio(!sound)})):
  h('p',{className:'note'},'A burst uses complete frames as the screen changes. Static screens can return fewer images.')),
 h('div',{className:'row between'},h('small',null,movie?'MP4 · H.264':'WebP · Lossless'),busy?h(Matrix,{live:true}):primary(movie?'Start Recording':'Capture Frames',()=>setAsk('start'),!!jobs.length)),
 ask&&h(Modal,{heading:'Screen recording access',close:()=>setAsk(false)},h('p',null,'macOS may ask for Screen Recording permission so Mars can '+(ask==='sources'?'list windows and displays.':'capture the selected source.')),h('div',{className:'row end'},btn('Cancel',()=>setAsk(false)),btn('Continue',start,null,'btn-lit'))))
}
function Timers(){
 const [kind,change]=state('Timer'),[label,setLabel]=state(''),[time,setTime]=state('5'),[rows,list]=state([]),[now,tick]=state(Date.now()),[ask,open]=state(false)
 const refresh=()=>run('schedule',{action:'list'},d=>list(d.items))
 effect(()=>{refresh();const t=setInterval(()=>tick(Date.now()),1000);return ()=>clearInterval(t)},[])
 function save(){
  open(false)
  const args={kind:kind.toLowerCase(),label:label||kind}
  if(kind==='Timer')args.seconds=Number(time)*60
  else{
   const d=new Date(time.replace(' ','T'))
   if(!Number.isFinite(+d))return notify('Use YYYY-MM-DD HH:MM in local time.',true)
   args.at=d.toISOString().replace(/\.\d+Z$/,'Z')
  }
  run('schedule',args,d=>{refresh();notify('Saved in '+d.backend)})
 }
 return h('div',{className:'centerForm'},motif('Timers'),h('h1',null,'Timers and reminders'),h('p',null,'Alarms use Mars notifications. Sleep and Focus can delay them.'),
 h(Segments,{items:['Timer','Alarm','Reminder'],value:kind,change:s=>{change(s);setTime(s==='Timer'?'5':'')}}),
 h('section',{className:'card stack'},input('Label',label,setLabel,{placeholder:'Review the cut'}),input(kind==='Timer'?'Minutes':'Local date and time',time,setTime,{placeholder:kind==='Timer'?'5':'YYYY-MM-DD HH:MM'})),
 h('div',{className:'row end'},primary('Set '+kind,()=>open(true),!time)),
 h('h2',null,'Upcoming notifications'),!rows.length&&h('p',null,'No active countdowns.'),
 rows.map(r=>h('div',{key:r.id,className:'card row'},h('span',{className:'grow'},r.label,h('small',null,when(r.due))),h('code',null,formatTime(Math.max(0,Math.ceil(r.due-now/1000)))),btn('+5 min',()=>run('schedule',{...r,action:'snooze',seconds:300},refresh)),ib('Cancel timer','close',()=>run('schedule',{action:'cancel',id:r.id},refresh)))),
 ask&&h(Modal,{heading:kind==='Reminder'?'Allow Reminders':'Allow notifications',close:()=>open(false)},h('p',null,kind==='Reminder'?'macOS may ask for Reminders access to add this item to your default list.':'macOS may ask for permission to deliver the alert.'),h('div',{className:'row end'},btn('Cancel',()=>open(false)),btn('Set '+kind,save,null,'btn-lit'))))
}
function Card({item:m,choose,picking,marked,view,remove}){
 const origin=ref(null)
 return h('article',{className:'asset'+(picking?' picking':'')+(marked?' marked':'')},
 h('div',{className:'assetHead'},
  picking&&h('button',{className:'mark',role:'checkbox','aria-checked':marked,'aria-label':'Select '+m.name,onClick:choose},h('span',{className:'box'},marked&&icon('check'))),
  h(MediaName,{text:m.name}),h('button',{className:'discard','aria-label':'Delete '+m.name,onClick:remove},icon('trash'))),
 h('button',{className:'picture','aria-label':(picking?'Select ':'Open ')+m.name,
  onPointerDown:e=>{origin.current=[e.clientX,e.clientY]},
  onPointerMove:e=>{const p=origin.current;if(p&&e.buttons===1&&Math.hypot(e.clientX-p[0],e.clientY-p[1])>7){
    origin.current=null;post('drag',{id:m.id})}},
  onClick:e=>{if(e.detail===0||origin.current){if(picking)choose(e);else view()}}},
 m.kind==='audio'?h(Matrix,{kind:'Mars',size:6}):h('img',{draggable:false,loading:'lazy',src:'mars-file://thumb/'+m.id,alt:'',onError:e=>{e.target.hidden=true;e.target.nextElementSibling.hidden=false}}),
 h('span',{className:'noPreview',hidden:true},'Preview unavailable'),m.kind!=='image'&&h('span',{className:'playBadge'},icon('play'))),
 h('small',{className:'assetInfo'},when(m.created)+' · '+(m.bytes/1e6).toFixed(2)+' MB'))
}
function Gallery({pair,compare,blocked,items,more,importFiles,filter,query,setQuery,remove,everything,picking,setPicking}){
 const [pick,set]=state([]),[mode,choose]=state('Grid')
 const bar=useGlass(pick.length>0&&!pair)
 const trigger=ref(null),anchor=ref(null),search=ref(query)
 search.current=query
 const has=id=>pick.some(m=>m.id===id)
 const two=pick.length===2,canExport=pick.length<=1000&&pick.every(m=>m.kind!=='audio')
 const canCompare=two&&pick.every(m=>m.kind==='image')
 const whole=items.length>0&&items.every(m=>has(m.id))&&(!more||pick.length>items.length)
 const selectAll=()=>everything().then(all=>{if(search.current===query)set(all)}).catch(report)
 function toggle(m,range){
  const from=items.findIndex(x=>x.id===anchor.current),to=items.indexOf(m)
  anchor.current=m.id
  if(range&&from>=0){
   const span=items.slice(Math.min(from,to),Math.max(from,to)+1)
   return set([...pick,...span.filter(x=>!has(x.id))])
  }
  set(has(m.id)?pick.filter(x=>x.id!==m.id):[...pick,m])
 }
 // Checkboxes exist only while Filter is on. Closing it forgets the selection.
 const done=()=>{set([]);anchor.current=null;setPicking(false)}
 // A selection never outlives what is on screen, so Delete cannot reach files a search has hidden.
 effect(()=>{set([]);anchor.current=null},[query])
 effect(()=>{
  const gone=({detail:m})=>{if(m.deleted)set(old=>old.filter(x=>!m.deleted.includes(x.id)))}
  window.addEventListener('mars',gone);return ()=>window.removeEventListener('mars',gone)
 },[])
 effect(()=>{
  if(pair||blocked)return
  const typing=()=>document.activeElement?.tagName==='INPUT'
  const onKey=e=>{
   if(typing()||!picking)return
   if(e.key==='Escape')return done()
   if(!pick.length)return
   if(['Backspace','Delete'].includes(e.key)){e.preventDefault();remove(pick)}
  }
  const onHost=({detail:m})=>{if(m.selectAll&&!typing()&&items.length){setPicking(true);selectAll()}}
  window.addEventListener('keydown',onKey);window.addEventListener('mars',onHost)
  return ()=>{window.removeEventListener('keydown',onKey);window.removeEventListener('mars',onHost)}
 })
 if(pair)return h(Comparison,{key:pair.ids.join(':'),pair,blocked,close:()=>{
  compare(null)
  requestAnimationFrame(()=>trigger.current?.focus())
 }})
 return h(F,null,
 h('div',{className:'libraryHead'},h('h1',null,filter),h('span',{className:'grow'}),
  picking&&items.length>0&&btn(whole?'Deselect All':'Select All',whole?()=>set([]):selectAll),
  h('div',{className:'search'},icon('zoom'),h('input',{'aria-label':'Search media',placeholder:'Search media',value:query,onChange:e=>setQuery(e.target.value)})),
  (picking||items.length>0)&&btn(picking?'Done':'Filter',picking?done:()=>setPicking(true),picking?null:'filter',picking?'btn-lit':'',{'aria-pressed':picking})),
 items.length?h(Scroll,{onEnd:more},h('div',{className:'grid'},items.map(m=>h(Card,{key:m.id,item:m,picking,marked:has(m.id),choose:e=>toggle(m,e.shiftKey),remove:()=>remove([m]),view:()=>run('present',{id:m.id})}))),more&&h('div',{className:'row center'},btn('Load More',more))):
 h(Empty,{text:query?'No media matches this search.':'Capture your screen or bring a file into Mars.',action:query?btn('Clear Search',()=>setQuery('')):primary('Import Media',importFiles)}),
 pick.length>0&&h('div',{ref:bar,className:'dock glass glass-dense'},ib('Clear selection','close',()=>set([])),h('span',{className:'count'},pick.length+' selected'),
 two&&canExport&&h(Segments,{items:['Grid','Split','Overlay','Diff'],value:mode,change:choose}),
 canCompare&&btn('Compare',()=>compare({ids:pick.map(m=>m.id)}),'compare','btn-lit',{ref:trigger}),
 canExport&&btn('Export',()=>run('compose',{ids:pick.map(m=>m.id),mode:two?mode.toLowerCase():'grid'},()=>set([])),'download'),
 btn('Delete',()=>remove(pick),'trash','danger')))
}
