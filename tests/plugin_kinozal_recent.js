// Synthetic routes only; no provider traffic.
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const host=fs.readFileSync('app/assets/plugins/host.js','utf8');
function probe(version,id,route,year,month,day,url,method){
  const requests=[];const FakeDate=class extends Date{constructor(){super(year,month,day)}};
  const ctx=vm.createContext({Date:FakeDate,Plugin:{id,path:'',manifest:JSON.stringify({version})},__movianLoadOption:()=>undefined,__movianReadStore:()=>'',__movianSaveStore:()=>true,__movianHttp:(u)=>{requests.push(u);return {status:200,headers:'',body:'synthetic'}}});
  vm.runInContext(host,ctx);
  vm.runInContext(`require('movian/service').create('Fixture',${JSON.stringify(route)},'video',true); new (require('movian/page').Route)(${JSON.stringify(route)},function(page){require('movian/http').request(${JSON.stringify(url)},{method:${JSON.stringify(method)}});page.appendItem('local','directory',{title:'fixture'});});openPluginPage(${JSON.stringify(route)});`,ctx);
  return requests[0];
}
const u='https://fixture.invalid/browse.php?s=&d=2021&w=3';
assert.equal(probe('0.1.3.10','KinoZal.TV','KinoZal.TV:nfilms:',2027,0,1,u,'GET'),u.replace('2021','2026'));
assert.equal(probe('0.1.3.10','KinoZal.TV','KinoZal.TV:films:',2027,2,1,u,'GET'),u.replace('2021','2027'));
assert.equal(probe('0.1.7','KinoZal.TV','KinoZal.TV:nfilms:',2027,2,1,u.replace('2021','2026'),'GET'),u.replace('2021','2027'));
for(const [v,id,r,m] of [['unknown','KinoZal.TV','KinoZal.TV:nfilms:','GET'],['0.1.3.10','other','KinoZal.TV:nfilms:','GET'],['0.1.3.10','KinoZal.TV','KinoZal.TV:search:2021','GET'],['0.1.3.10','KinoZal.TV','KinoZal.TV:nfilms:','POST']]) assert.equal(probe(v,id,r,2027,2,1,u,m),u);
console.log('KinoZal recent-year scope/rollover and explicit-search preservation passed');
