// SPDX-License-Identifier: GPL-3.0-or-later
// API-v2 plugin-private KV capabilities. No network, credentials or user stores.
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const host = fs.readFileSync('app/assets/plugins/host.js', 'utf8');
const stores = new Map(), writes = [];
function run(id, script) {
    const ctx = vm.createContext({
        Plugin:{id, manifest:'{}',path:'plugin:/'},
        __movianLoadOption:()=>undefined,
        __movianReadStore:name=>stores.get(id+'\0'+name)||'',
        __movianSaveStore:(name,value)=>{
            assert(Buffer.byteLength(value)<=32768);
            writes.push([id,name]); stores.set(id+'\0'+name,value); return true;
        },
        __movianHttp:()=>{throw Error('Network disabled');}
    });
    vm.runInContext(host,ctx);
    vm.runInContext(`
        var kv=require('native/kvstore');
        require('movian/service').create('Synthetic KV','test','video',true);
        new (require('movian/page').Route)('test',function(page){
            function row(value){page.appendItem('value:'+String(value),'directory',{});}
            ${script}
        });`,ctx);
    return Array.from(ctx.openPluginPage('test').items, row=>row.url);
}
assert.deepStrictEqual(run('a', `
    row(kv.getString('url','domain','missing'));
    row(kv.getString('url','domain','missing','fallback'));
    row(kv.getInteger('url','domain','missing',23));
    row(kv.getBoolean('url','domain','missing',false));
`), ['value:', 'value:fallback', 'value:23', 'value:false']);
assert.strictEqual(writes.length,0);
assert.deepStrictEqual(run('a', `
    kv.set('url','domain','title','test');
    kv.set('url','domain','empty','');
    kv.set('url','domain','integer',-17);
    kv.set('url','domain','boolean',false);
    kv.set('url','domain','numeric-string','42');
    kv.set('url','domain','invalid-integer','not integer');
    kv.set('url','other','title','domain private');
    kv.set('other','domain','title','url private');
    kv.set('a:b','c','d','tuple1');
    kv.set('a','b:c','d','tuple2');
    kv.set('../not-a-file','__proto__','constructor','ordinary data');
    row(kv.getString('url','domain','title'));
`),['value:test']);
assert.strictEqual(writes.length,1);
assert.deepStrictEqual(run('a', `
    row(kv.getString('url','domain','title'));
    row(kv.getString('url','domain','empty','fallback'));
    row(kv.getInteger('url','domain','integer',0));
    row(kv.getBoolean('url','domain','boolean',true));
    row(kv.getInteger('url','domain','numeric-string',0));
    row(kv.getInteger('url','domain','invalid-integer',9));
    row(kv.getString('url','other','title'));
    row(kv.getString('other','domain','title'));
    row(kv.getString('a:b','c','d')); row(kv.getString('a','b:c','d'));
    row(kv.getString('../not-a-file','__proto__','constructor'));
`), ['value:test','value:','value:-17','value:false','value:42','value:9','value:domain private','value:url private','value:tuple1','value:tuple2','value:ordinary data']);
assert.strictEqual(writes.length,1);
assert.deepStrictEqual(run('b',`row(kv.getString('url','domain','title','isolated'));`),['value:isolated']);
assert.deepStrictEqual(run('a', `
    function reject(name, value) { try {kv.set('url','domain',name,value);row('accepted');} catch(e) {row('rejected');} }
    reject('title',Array(12001).join('漢')); // 36k native bytes
    reject('title',Array(32761).join('x')); // fits value, but not aggregate
    reject('title',{});reject('title',NaN);reject('title',Infinity);reject('title',2.5);
    reject(Array(130).join('x'),'bad');
    row(kv.getString('url','domain','title'));
`),Array(7).fill('value:rejected').concat('value:test'));
assert.strictEqual(writes.length,1);
assert.deepStrictEqual(run('c', `
    for(var i=0;i<256;i++)kv.set('u','d','k'+i,'v');
    try {kv.set('u','d','overflow','x');row('accepted');}catch(e){row('bounded');}
    kv.set('u','d','k0','new');row(kv.getString('u','d','k0'));
`),['value:bounded','value:new']);
assert.strictEqual(writes.length,2);
assert.strictEqual(stores.size,2);
console.log('Native KV typed defaults, persistent replay, plugin isolation, tuple keys, atomic snapshot bounds passed');
