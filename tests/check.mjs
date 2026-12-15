import assert from 'node:assert/strict'
import {readFileSync as read} from 'node:fs'
import vm from 'node:vm'
const source=p=>read(p,'utf8')
const schema=JSON.parse(source('integration/tools.json'))
assert.equal(schema.length,8)
const impl=source('native/Actions.inc')
for(const {name,inputSchema} of schema){
 assert.ok(impl.includes('op isEqual:@"'+name+'"'),name)
 assert.equal(inputSchema.additionalProperties,false)
 assert.equal(inputSchema.type,'object')
}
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
console.log('Tool names, schemas, dot engine and React runtime passed.')
