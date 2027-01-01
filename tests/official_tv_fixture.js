// SPDX-License-Identifier: GPL-3.0-or-later
// Pass the checkout, privately extracted official tv plugin folder, and synthetic M3U file. No network.
const fs=require('fs'),path=require('path'),vm=require('vm'),assert=require('assert');
const [repo,dir,playlist]=process.argv.slice(2);
const body=fs.readFileSync(playlist,'utf8');
const ctx=vm.createContext({
  Plugin:{manifest:fs.readFileSync(path.join(dir,'plugin.json'),'utf8'),id:'tv',path:''},
  __movianReadStore:()=>'',__movianSaveStore:()=>true,__movianLoadOption:()=>undefined,
  __movianLoadZipModule:n=>fs.readFileSync(path.join(dir,n),'utf8'),
  __movianHttp:(u)=>{assert.strictEqual(u,'http://127.0.0.1:19081/playlist.m3u');return {status:200,headers:'Content-Type: text/plain',body};}
});
vm.runInContext(fs.readFileSync(path.join(repo,'app/assets/plugins/host.js'),'utf8'),ctx);
vm.runInContext(fs.readFileSync(path.join(dir,'tv.js'),'utf8'),ctx);
const p=ctx.openPluginPage('m3u:http%3A%2F%2F127.0.0.1%3A19081%2Fplaylist.m3u:Movian%20QA');
console.log(JSON.stringify(p,null,2));
assert(p.items.some(x=>x.type==='stream'&&x.url==='hls:http://127.0.0.1:19081/hls/stream.m3u8'));
assert(p.items.some(x=>x.type==='stream'&&x.url==='http://127.0.0.1:19081/qa.mp4'));
