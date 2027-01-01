// SPDX-License-Identifier: GPL-3.0-or-later
// Generic API-v2 regression; no network, plugin archives or credentials.
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const host = fs.readFileSync('app/assets/plugins/host.js', 'utf8');
let requests = [];
function context() {
    const ctx = vm.createContext({
        Plugin: {id:'callback-qa',path:'',manifest:'{}'},
        __movianLoadOption:()=>undefined,
        __movianReadStore:()=>'',__movianSaveStore:()=>true,
        __movianHttp:(url)=>{
            requests.push(url);
            if (url.endsWith('/transport-error')) throw new Error('transport error');
            if (url.endsWith('/http-error')) return {status:503,headers:'',body:'unavailable'};
            const n = parseInt(url.split('/').pop(),10);
            return {status:200,headers:'Content-Type: text/plain',body:Number.isFinite(n) ? String(n) : 'OK'};
        }
    });
    vm.runInContext(host,ctx);
    return ctx;
}
let ctx=context();
const calls=vm.runInContext(`
    var http = require('movian/http'), events = [];
    events.push(http.request('https://fixture.invalid/sync').toString());
    http.request('https://fixture.invalid/callback', {}, function(err,res) { events.push([!!err,res.toString()]); });
    http.request('https://fixture.invalid/short', function(err,res) { events.push([!!err,res.statuscode]); });
    http.request('https://fixture.invalid/transport-error', {}, function(err,res) { events.push([!!err,res===null]); });
    http.request('https://fixture.invalid/http-error', {}, function(err,res) { events.push([!!err,res===null]); });
    http.request('https://fixture.invalid/http-error',{noFail:true},function(err,res){events.push([!!err,res.statuscode]);});
    var throwCount=0;
    try {
        http.request('https://fixture.invalid/throw-callback',{},function(){++throwCount;throw new Error('callback error');});
    } catch (e) { events.push(e.message); }
    events.push(throwCount);
    JSON.stringify(events);
`,ctx);
assert.deepStrictEqual(JSON.parse(calls),['OK',[false,'OK'],[false,200],[true,true],[true,true],[false,503],'callback error',1]);
assert.strictEqual(requests.length,7);
ctx=context();
vm.runInContext(`
    var http=require('movian/http');
    require('movian/service').create('Synthetic IPTV','catalog','video',true);
    new (require('movian/page').Route)('catalog', function(page){
        var next=1, pending=false;
        function load() {
            if(pending||next>3) return;
            pending=true;
            http.request('https://fixture.invalid/page/'+next,{},function(err,res){
                if(err){page.error('Unavailable');page.haveMore(false);pending=false;return;}
                var n=Number(res.toString());
                page.appendItem('channel:'+n,'directory',{title:'Channel '+n});
                next++;pending=false;page.haveMore(next<=3);
            });
        }
        page.asyncPaginator=load;load();
    });
    new (require('movian/page').Route)('channel:(.*)', function(page,n){
        page.type='video';
        page.source='videoparams:'+JSON.stringify({title:'Synthetic Channel '+n,sources:[{url:'http://fixture.invalid/test.m3u8'}]});
    });
`,ctx);
let page=ctx.openPluginPage('catalog');
assert.strictEqual(page.items[0].url,'channel:1');
assert.strictEqual(page.items[1].type,'next');
page=ctx.openPluginPage(page.items[1].url);
assert.strictEqual(page.items[0].url,'channel:2');
assert.strictEqual(page.items[1].type,'next');
page=ctx.openPluginPage(page.items[1].url);
assert.strictEqual(page.items[0].url,'channel:3');
assert.strictEqual(page.items.length,1);
const video=ctx.openPluginPage(page.items[0].url);
assert.strictEqual(video.items[0].url,'hls:http://fixture.invalid/test.m3u8');
assert.strictEqual(video.items[0].title,'Synthetic Channel 3');
console.log('HTTP callback success/error/throw exactly once; callback pagination and video source passed');
