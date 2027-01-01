// SPDX-License-Identifier: GPL-3.0-or-later
// Native-neutral API-v2 bounded global integer setting regression.
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const host=fs.readFileSync('app/assets/plugins/host.js','utf8');
function run(value,extra='',check) {
    const ctx=vm.createContext({
        Plugin:{id:'integer-fixture',manifest:'{}',path:'plugin:/'},
        __movianLoadOption:id=>id==='buffer'?value:undefined,
        __movianReadStore:()=>'',__movianSaveStore:()=>true,
        __movianHttp:()=>{throw Error('Network disabled');}
    });
    vm.runInContext(host,ctx);
    vm.runInContext(`
        var s=require('movian/settings').globalSettings('fixture','Fixture'), observed;
        s.createInt('buffer','Buffer',20,10,35,10,'s',function(v){observed=v;});
        ${extra}
        require('movian/service').create('Fixture','fixture','video',true);
        new (require('movian/page').Route)('fixture',function(p) {
            p.appendItem(String(observed),'directory',{title:typeof observed});
        });`,ctx);
    const items=ctx.openPluginPage('#settings').items, row=items[0], route=ctx.openPluginPage('fixture').items[0];
    if(check) check(items);
    assert.strictEqual(route.title,'number');
    assert.strictEqual(route.url,row.detail.replace(' s',''));
    return [row.detail,row.url];
}
assert.deepStrictEqual(run(undefined),['20 s','buffer=30']);
assert.deepStrictEqual(run('30'),['30 s','buffer=35']);
assert.deepStrictEqual(run('35'),['35 s','buffer=10']);
assert.deepStrictEqual(run('10'),['10 s','buffer=20']);
for(const invalid of ['-1','36','3.5','NaN','Infinity','20x','99999999999',' 30'])
    assert.deepStrictEqual(run(invalid),['20 s','buffer=30']);
for(const expression of [
    "s.createInt('../bad','Bad',0,0,1,1,'',function(){});",
    "s.createInt('bad','Bad',0,2,1,1,'',function(){});",
    "s.createInt('bad','Bad',0,0,1,0,'',function(){});",
    "s.createInt('bad','Bad',NaN,0,1,1,'',function(){});",
    "s.createInt('bad','Bad',0,-2147483649,1,1,'',function(){});"
]) assert.throws(()=>run(undefined,expression),/Invalid plugin integer setting/);
run(undefined,`
    s.createInt('wide','Wide',2147483646,-2147483648,2147483647,2147483647,'',function(v){if(v!==2147483646)throw Error('wrong');});
    s.createInt('fixed','Fixed',10,10,10,1,'',function(v){if(v!==10)throw Error('wrong');});
    for(var i=0;i<20;i++) s.createInt('cap'+i,'Cap',0,0,1,1,'',function(){});
`,items=>{
    assert.strictEqual(items.length,16);
    assert.strictEqual(items[1].url,'wide=2147483647');
    assert.strictEqual(items[2].type,'notice');
    assert.strictEqual(items[2].url,'');
});
console.log('Integer setting defaults, typed callbacks, cycle/clamp/wrap and invalid bounds/persisted values passed');
