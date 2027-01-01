// SPDX-License-Identifier: GPL-3.0-or-later
// Native-neutral API-v2 page metadata and bounded synchronous liveness.
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const host = fs.readFileSync('app/assets/plugins/host.js','utf8');
const ctx = vm.createContext({
    Plugin:{id:'fixture',manifest:'{}',path:'plugin:/'},
    __movianReadStore:()=>'',__movianSaveStore:()=>true,__movianLoadOption:()=>undefined,
    __movianHttp:()=>{throw Error('Network disabled');}
});
vm.runInContext(host,ctx);
vm.runInContext(`
var prop = require('movian/prop'), savedRoot;
if (prop.createRoot || prop.global) throw Error('Unsupported GLW/global APIs advertised');
require('movian/service').create('Synthetic model','test','video',true);
new (require('movian/page').Route)('test',function(page){
    savedRoot = page.root;
    if (prop.isZombie(page.root) || !prop.isZombie({})) throw Error('Unexpected root lifecycle');
    if (page.root.model !== page.model || page.model.metadata !== page.metadata || page.root.url !== 'test')
        throw Error('Missing model aliases');
    if (page.entries !== 0) throw Error('Missing initial entry count');
    page.entries += 2;
    page.model.metadata.title = 'Model title';
    page.metadata.notice = 'Model notice';
    page.loading = true;
    if (!page.model.loading || page.root.entries !== 2) throw Error('Missing alias update');
    page.appendItem('local:one','directory',{title:'Item'});
    page.paginator = function () {
        if (prop.isZombie(savedRoot)) throw Error('Paginator lost root');
        page.entries += 1;
        page.appendItem('local:two','directory',{title:'Count '+page.root.entries});
        return false;
    };
});
new (require('movian/page').Route)('source',function(page){
    savedRoot = page.root;
    page.model.type = 'video';
    page.root.source = 'http://example.invalid/fixture.mp4';
    page.model.metadata.title = 'Source alias';
});
new (require('movian/page').Route)('error',function(page){
    savedRoot = page.root;
    throw Error('Synthetic route failure');
});
`,ctx);
const first=ctx.openPluginPage('test');
assert.strictEqual(first.title,'Model title');
assert.strictEqual(first.notice,'Model notice');
assert.strictEqual(first.items[1].type,'next');
assert(vm.runInContext('prop.isZombie(savedRoot)',ctx));
const second=ctx.openPluginPage(first.items[1].url);
assert.strictEqual(second.items[0].title,'Count 3');
assert(vm.runInContext('prop.isZombie(savedRoot)',ctx));
const source=ctx.openPluginPage('source');
assert.strictEqual(source.title,'Source alias');
assert.strictEqual(source.items[0].url,'http://example.invalid/fixture.mp4');
assert(vm.runInContext('prop.isZombie(savedRoot)',ctx));
assert.throws(()=>ctx.openPluginPage('error'),/Synthetic route failure/);
assert(vm.runInContext('prop.isZombie(savedRoot)',ctx));
console.log('Page/model aliases, metadata notice, synchronous paginator liveness, source alias and failure cleanup passed');
