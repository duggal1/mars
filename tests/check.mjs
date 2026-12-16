import assert from 'node:assert/strict'
import {readFileSync as read} from 'node:fs'
import vm from 'node:vm'
const source=p=>read(p,'utf8')
const schema=JSON.parse(source('integration/tools.json'))
assert.equal(schema.length,9)
const impl=source('native/Actions.inc')
for(const {name,inputSchema} of schema){
 assert.ok(impl.includes('op isEqual:@"'+name+'"'),name)
 assert.equal(inputSchema.additionalProperties,false)
 assert.equal(inputSchema.type,'object')
}
assert.match(source('LICENSE'),/GNU AFFERO GENERAL PUBLIC LICENSE\s+Version 3/)
assert.ok(source('Cargo.toml').includes('license="AGPL-3.0-only"'))
const version=source('Cargo.toml').match(/^version="(.+)"$/m)[1]
assert.ok(source('Info.plist').includes('<key>CFBundleShortVersionString</key><string>'+version+'</string>'),'app and CLI versions differ')
const tool=name=>schema.find(t=>t.name===name).inputSchema.properties
for(const name of ['capture','record'])for(const key of ['url','width','height','scale'])assert.ok(tool(name)[key],name+'.'+key)
assert.equal(tool('record').scroll.type,'boolean')
assert.equal(tool('capture').scroll,undefined)
// Every capability the host knows must be visible in Agents, or nobody can grant it.
const caps=[...source('native/Policy.inc').match(/allCaps\(void\)\{([^}]+)\}/)[1].matchAll(/@"(\w+)"/g)].map(m=>m[1])
const names=source('ui/views.js').match(/capNames=\{([^}]+)\}/)[1]
assert.ok(caps.includes('web_capture'))
for(const cap of caps)assert.ok(names.includes(cap+':'),cap)
const engine=source('ui/dots.js')
assert.ok(source('design.md').includes(engine))
const dots=await import('data:text/javascript;base64,'+Buffer.from(engine).toString('base64'))
assert.equal(dots.bitmap('Mars').cols,23)
assert.equal(dots.bitmap('Mars').rows,7)
assert.equal(dots.art(['.#'])(1,0),1)
assert.equal(dots.meter([0,1],5,true)(1,2),2)
const rt={window:{},setTimeout,clearTimeout,queueMicrotask}
vm.runInNewContext(source('ui/vendor/react.js'),rt)
assert.equal(typeof rt.window.ReactDOM.createRoot,'function')
assert.equal(rt.window.React.version,rt.window.ReactDOM.version)
// Deleting belongs to the person at the window. No agent tool may reach it.
assert.ok(source('native/Host.inc').includes('op isEqual:@"delete"'))
assert.ok(!impl.includes('@"delete"')&&!source('integration/tools.json').includes('delete'))
console.log('Tool names, schemas, dot engine and React runtime passed.')

const comparison={h:(_tag,props)=>props,icon:()=>null}
vm.runInNewContext(source('ui/compare.js'),comparison)
const images=[{width:800,height:600},{width:640,height:900}]
const area=bounds=>({...comparison.comparisonArea(images,bounds)})
assert.deepEqual(area(),{x:0,y:0,w:800,h:900})
assert.deepEqual(area({x:799,y:899,width:1,height:1}),{x:767,y:867,w:33,h:33})
assert.deepEqual(area({x:0,y:0,width:10,height:10}),{x:0,y:0,w:42,h:42})
let position=50
const slider=()=>comparison.Wipe({value:position,change:n=>{position=n}})
for(const [key,expected] of [['ArrowLeft',49],['End',100],['ArrowUp',100],['Home',0],['ArrowDown',0]]){
 slider().onKeyDown({key,preventDefault(){}})
 assert.equal(position,expected)
}
slider().onPointerMove({clientX:73,currentTarget:{hasPointerCapture:()=>true,getBoundingClientRect:()=>({left:23,width:200})}})
assert.equal(position,25)
console.log('Comparison crop bounds and keyboard and pointer controls passed.')

const frames={}
vm.runInNewContext(source('ui/device.js')+';Object.assign(globalThis,{devices,deviceShape,landscape,fromPhone})',frames)
for(const name of Object.keys(frames.devices))for(const flat of [false,true]){
 const s=frames.deviceShape(name,flat)
 assert.ok(s.x>0&&s.y>0&&s.x+s.sw<s.W&&s.y+s.sh<s.H,name+': the screen leaves its frame')
 if(s.island){const [x,y,w,h]=s.island;assert.ok(x>0&&y>0&&x+w<s.sw&&y+h<s.sh,name+': the island leaves the screen')}
 assert.equal(s.sw>s.sh,flat||name==='Desktop')
}
assert.equal(frames.landscape({w:1920,h:1080}),true)
assert.equal(frames.landscape(null),false)
assert.equal(frames.fromPhone({w:1206,h:2622}),true)
assert.equal(frames.fromPhone({w:780,h:1688}),false)
console.log('Device frame geometry passed.')
