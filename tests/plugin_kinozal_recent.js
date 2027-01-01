// Synthetic routes only; no provider traffic. Fail if host rewrite uses Date.
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const host=fs.readFileSync('app/assets/plugins/host.js','utf8');
function probe(version,id,route,hint,url,method){
  const requests=[];const ForbiddenDate=function(){throw new Error('Duktape Date must not execute')};
  const ctx=vm.createContext({Date:ForbiddenDate,Plugin:{id,path:'',manifest:JSON.stringify({version})},__movianRecentYear:hint,__movianLoadOption:()=>undefined,__movianReadStore:()=>'',__movianSaveStore:()=>true,__movianHttp:(u)=>{requests.push(u);return {status:200,headers:'',body:'synthetic'}}});
  vm.runInContext(host,ctx);
  vm.runInContext(`require('movian/service').create('Fixture',${JSON.stringify(route)},'video',true); new (require('movian/page').Route)(${JSON.stringify(route)},function(page){require('movian/http').request(${JSON.stringify(url)},{method:${JSON.stringify(method)}});page.appendItem('local','directory',{title:'fixture'});});openPluginPage(${JSON.stringify(route)});`,ctx);
  return requests[0];
}
const u='https://fixture.invalid/browse.php?s=&d=2021&w=3';
assert.equal(probe('0.1.3.10','KinoZal.TV','KinoZal.TV:nfilms:',2026,u,'GET'),u.replace('2021','2026'));
assert.equal(probe('0.1.3.10','KinoZal.TV','KinoZal.TV:films:',2027,u,'GET'),u.replace('2021','2027'));
assert.equal(probe('0.1.7','KinoZal.TV','KinoZal.TV:nfilms:',2027,u.replace('2021','2026'),'GET'),u.replace('2021','2027'));
for(const [v,id,r,m] of [['unknown','KinoZal.TV','KinoZal.TV:nfilms:','GET'],['0.1.3.10','other','KinoZal.TV:nfilms:','GET'],['0.1.3.10','KinoZal.TV','KinoZal.TV:search:2021','GET'],['0.1.3.10','KinoZal.TV','KinoZal.TV:nfilms:','POST']]) assert.equal(probe(v,id,r,2027,u,m),u);
for(const hint of [undefined,0,2019,2101,2027.5,'2027',NaN])assert.equal(probe('0.1.3.10','KinoZal.TV','KinoZal.TV:nfilms:',hint,u,'GET'),u);
for(const url of [u.replace('s=','s=explicit'),u.replace('s=&',''),u+'&d=2021',u+'&s=explicit',u+'&s=',u+'#fragment',u.replace('browse.php','details.php'),u.replace('2021','2020')])
  assert.equal(probe('0.1.3.10','KinoZal.TV','KinoZal.TV:nfilms:',2027,url,'GET'),url);
assert.equal(probe('0.1.7','KinoZal.TV','KinoZal.TV:serials:',2026,u.replace('2021','2026'),'GET'),u.replace('2021','2026'));
console.log('KinoZal native year hint: no Date, exact scope/invalid hint/explicit-search and duplicate-key preservation passed');
