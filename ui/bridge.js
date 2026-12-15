const bridge=window.webkit?.messageHandlers?.mars,waiting=new Map()
let seq=0
const post=(op,args={})=>bridge?.postMessage({op,args})
const call=(op,args={})=>new Promise((resolve,reject)=>{
 if(!bridge)return reject(new Error('Open Mars.app to use local tools.'))
 const id=++seq;waiting.set(id,{resolve,reject})
 bridge.postMessage({op,args,seq:id})
})
function notify(text,error=false){window.dispatchEvent(new CustomEvent('notice',{detail:{text,error}}))}
const report=e=>notify(e.message||String(e),true)
function run(op,args,cb){return call(op,args).then(cb).catch(report)}
window.receive=m=>{
 if(m.seq){
  const p=waiting.get(m.seq);waiting.delete(m.seq)
  if(p)m.data?.error?p.reject(new Error(m.data.error)):p.resolve(m.data)
 }else window.dispatchEvent(new CustomEvent('mars',{detail:m}))
}
window.addEventListener('contextmenu',e=>e.preventDefault())
window.addEventListener('keydown',e=>{
 if(e.metaKey&&e.key==='q')post('window',{cmd:'quit'})
 if(e.metaKey&&e.key==='w')post('window',{cmd:'close'})
})
