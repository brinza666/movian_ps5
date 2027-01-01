// Synthetic playlist only; actual host and bundled service, mocked HTTP.
const assert=require('assert'),fs=require('fs'),vm=require('vm');
const host=fs.readFileSync('app/assets/plugins/host.js','utf8');
const plugin=fs.readFileSync('app/assets/plugins/local-samples/plugin.js','utf8');
const URL='http://127.0.0.1:8765/channels.m3u';
const route='movian-ps5-samples:my-iptv';
function open(config,playlist,url=route,status=200,fail=false,bytes=0){
  const requests=[];
  const ctx=vm.createContext({
    Plugin:{id:'movian-ps5-samples',path:'',manifest:'{}'},
    __movianLoadOption:key=>key==='iptv_url'?config:undefined,
    __movianReadStore:()=>'',__movianSaveStore:()=>true,
    __movianHttp:(u,post,headers)=>{requests.push([u,post,headers]);if(fail)throw Error('fixture transport');
      return {status,headers:'Content-Type: application/x-mpegURL\r\n',body:playlist,bytes:bytes?{length:bytes}:undefined};}
  });
  vm.runInContext(host,ctx);vm.runInContext(plugin,ctx);
  const page=vm.runInContext('openPluginPage('+JSON.stringify(url)+')',ctx);
  return {page,requests};
}
const sample='\uFEFF#EXTM3U x-tvg-url="ignored"\r\n'+
'#EXTINF:-1 tvg-name="Quoted, attr",<One> & second, title\r\nclip.mp4\r\n'+
'#EXTINF:-1,HTTP HLS\r\n/live/stream.m3u8\r\n'+
'#EXTINF:-1,HTTPS MP4\r\nhttps://fixture.invalid/movie.mp4\r\n'+
'#EXTINF:-1,HTTPS HLS\r\nhttps://fixture.invalid/live.m3u8\r\n'+
'#EXTINF:-1,unsafe\r\nfile:///tmp/hidden.mp4\r\n'+
'#EXTINF:-1,unsafe credentials\r\nhttp://name:secret@fixture.invalid/clip.mp4\r\n'+
'#EXTINF:-1,query secret\r\nhttp://fixture.invalid/clip.mp4?token=hidden\r\n'+
'#EXTVLCOPT:http-user-agent=custom\r\n#EXTINF:-1,custom headers\r\nhttp://fixture.invalid/clip.mp4\r\n'+
'#EXTINF:-1 drm="widevine",drm\r\nhttp://fixture.invalid/clip.mp4\r\n'+
'#EXTINF:-1,unsupported protocol\r\nudp://fixture.invalid/movie.mp4\r\n'+
'#EXTINF:-1,parent\r\n../clip.mp4\r\n'+
'#EXTINF:-1,unsupported TS\r\nhttp://fixture.invalid/channel.ts\r\n';
let r=open(URL,sample);
assert.equal(r.requests.length,1);assert.equal(r.requests[0][0],URL);assert.equal(r.requests[0][1],false);
assert.deepEqual(Array.from(r.page.items).map(row=>[row.type,row.url]),
 [['stream','http://127.0.0.1:8765/clip.mp4'],['stream','hls:http://127.0.0.1:8765/live/stream.m3u8'],['stream','https://fixture.invalid/movie.mp4'],['notice','']]);
assert(r.page.items[0].title.includes('second, title')&&!r.page.items[0].title.includes('<'));
assert(r.page.items[3].title.includes('HTTPS HLS not supported'));
assert(r.page.notice.includes('8 unsupported/unsafe'));
for(const bad of ['', 'file:///local.m3u','http://user:pw@fixture.invalid/a.m3u','https://fixture.invalid/a.m3u?token=x',
'http://fixture.invalid//a.m3u','http://fixture.invalid/../a.m3u','http://fixture.invalid:99999/a.m3u',
'http://fixture.invalid/a.m3u\n','https://fixture.invalid/a.m3u#frag','http://fixture.invalid/%61.m3u']){
 r=open(bad,sample);assert.equal(r.requests.length,0);assert(r.page.notice.includes('Set your authorized'));
}
r=open(URL,sample,'movian-ps5-samples:home');assert.equal(r.requests.length,0);assert(r.page.items.some(x=>x.title==='My IPTV / M3U playlist'));
r=open(URL,sample,'#settings');assert.equal(r.requests.length,0);assert(r.page.items.some(x=>x.url==='iptv_url='&&x.detail===URL));
for(const [text,notice] of [['<html>bad</html>','Expected'],['#EXTM3U\n#EXT-X-KEY:METHOD=AES-128\nclip.mp4','not an HLS'],
 ['#EXTM3U\n'+('X'.repeat(262145)),'exceeds'],['#EXTM3U\nfile:///tmp/no','No supported']]){
 r=open(URL,text);assert.equal(r.page.items.length,0);assert(r.page.notice.includes(notice));
}
r=open(URL,sample,route,302);assert.equal(r.requests.length,1);assert(r.page.notice.includes('redirects'));
r=open(URL,sample,route,200,true);assert(r.page.notice.includes('Could not load'));
r=open(URL,sample,route,200,false,262145);assert(r.page.notice.includes('exceeds'));
const many='#EXTM3U\n'+Array.from({length:36},(_,i)=>'#EXTINF:-1,Channel '+i+'\nclip'+i+'.mp4\n').join('');
r=open(URL,many);assert.equal(r.page.items.length,16);assert.equal(r.page.items[15].type,'next');
let second=open(URL,many,r.page.items[15].url);assert.equal(second.page.items[0].title,'Channel 15');assert.equal(second.page.items[15].type,'next');
let third=open(URL,many,second.page.items[15].url);assert.equal(third.page.items.length,6);assert.equal(third.page.items[0].title,'Channel 30');
console.log('My IPTV M3U: bounded parsing, direct rows, credentials/instructions/DRM refusal, HTTPS HLS notice, no implicit fetch, settings and replay pagination passed');
