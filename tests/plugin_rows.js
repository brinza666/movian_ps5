// SPDX-License-Identifier: GPL-3.0-or-later
// Optional argument: installed rutorm.zip. Never access the network or user settings.
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const host = fs.readFileSync('app/assets/plugins/host.js', 'utf8');
function walk(script, manifest = '{}', route = '', body = '') {
    const rows = [];

    for (let i = 0; i < 12; ++i) {
        const ctx = vm.createContext({
            Plugin: {manifest, path: '', id: JSON.parse(manifest).id},
            __movianReadStore: () => "", __movianSaveStore: () => true,
            __movianLoadOption: key => key === 'tosaccepted' ? '1' : undefined,
            __movianHttp: () => ({status: 200, headers: '', body})
        });
        vm.runInContext(host, ctx);
        vm.runInContext(script, ctx);
        const items = ctx.openPluginPage(route).items;
        assert(items.length <= 16);
        const next = items.length && items[items.length - 1].type === 'next' && items.pop();
        rows.push(...items.map(item => item.url));
        if (!next) return rows;
        route = next.url;
    }
    throw Error('Pagination loop');
}
for (const count of [0, 15, 16, 17, 31, 32, 48]) {
    for (const asyncRows of [0, 18]) {
        const rows = walk(`
            require('movian/service').create('Test', 'test', 'video', true);
            new (require('movian/page').Route)('test', function (page) {
                function emit(start, count) {
                    for (var i = 0; i < count; ++i)
                        page.appendItem('row:' + (start + i), 'directory', {});
                }
                emit(0, ${count});
                page.haveMore(${asyncRows});
                page.asyncPaginator = function () { emit(${count}, ${asyncRows}); };
            });`);
        assert.deepStrictEqual(rows, Array.from({length: count + asyncRows}, (_, i) => 'row:' + i));
    }
}
// Legacy synchronous API-v2 paginator starts on assignment; its boolean
// result determines whether another page exists. Exercise the same fresh-VM
// route replay used by the native plugin worker, including window overflow.
for (const pages of [[1, 2, 3], [16, 17, 18], [31, 32, 4], [2, 0]]) {
    const expected = [];
    pages.forEach((count, index) => {
        for (let i = 0; i < count; ++i) expected.push('legacy:' + index + ':' + i);
    });
    const script = `
        require('movian/service').create('Legacy', 'test', 'video', true);
        new (require('movian/page').Route)('test', function(page) {
            var pages = ${JSON.stringify(pages)}, index = 0;
            function emit() {
                for (var i = 0; i < pages[index]; ++i)
                    page.appendItem('legacy:' + index + ':' + i, 'directory', {});
            }
            emit();
            page.paginator = function() { ++index; emit(); return index + 1 < pages.length; };
        });`;
    assert.deepStrictEqual(walk(script), expected);
}
assert.deepStrictEqual(walk(`
    require('movian/service').create('Both', 'test', 'video', true);
    new (require('movian/page').Route)('test', function(page) {
        page.appendItem('initial', 'directory', {});
        page.paginator = function() { throw Error('Async paginator takes precedence'); };
        page.asyncPaginator = function() { page.appendItem('async', 'directory', {}); page.haveMore(false); };
    });`), ['initial', 'async']);
assert.deepStrictEqual(walk(`
    require('movian/service').create('Ended', 'test', 'video', true);
    new (require('movian/page').Route)('test', function(page) {
        page.appendItem('initial', 'directory', {});
        page.paginator = function() { throw Error('Explicit end must stop'); };
        page.haveMore(false);
    });`), ['initial']);
assert.deepStrictEqual(walk(`
    require('movian/service').create('Bounded', 'test', 'video', true);
    new (require('movian/page').Route)('test', function(page) {
        var n = 0; page.appendItem('page:' + n, 'directory', {});
        page.paginator = function() { page.appendItem('page:' + (++n), 'directory', {}); return true; };
    });`), ['page:0', 'page:1', 'page:2', 'page:3']);

const broken = 'torrent:browse:http://rutor.info//d.rutor.info/download/42';
const fixed = 'torrent:browse:http://d.rutor.info/download/42';
const unchanged = [fixed, broken + '?a=1', broken.replace('d.rutor.info', 'other.invalid')];
const emitLinks = `
    require('movian/service').create('Test', 'test', 'video', true);
    new (require('movian/page').Route)('test', function (page) {
        ${JSON.stringify([broken, ...unchanged])}.forEach(function (uri) {
            page.appendItem(uri, 'directory', {});
        });
    });`;
assert.deepStrictEqual(walk(emitLinks, '{"id":"RuTor.org"}'), [fixed, ...unchanged]);
assert.deepStrictEqual(walk(emitLinks), [broken, ...unchanged]);

function kinozalWatch(body) {
    const ctx = vm.createContext({
        Plugin: {id: 'KinoZal.TV', manifest: '{}', path: ''},
        __movianReadStore: () => '', __movianSaveStore: () => true,
        __movianLoadOption: key => key === 'tosaccepted' ? '1' : undefined,
        __movianHttp: () => ({status: 200, headers: '', body})
    });
    vm.runInContext(host, ctx);
    vm.runInContext(`
        require('movian/service').create('KinoZal', 'kz', 'video', true);
        new (require('movian/page').Route)('kz:item', function (page) {
            require('movian/http').request('https://mirror.example/details.php?id=2161687');
            page.appendItem('torrent:browse:' + null, 'video', {title: 'Watch'});
        });`, ctx);
    return ctx.openPluginPage('kz:item').items[0];
}
function kinozalBar(href) {
    return '<table class="w100p torrent-download-bar"><a href="' + href +
        '"><span class="dwl_btn">dl</span></table>';
}
const downloadRow = kinozalWatch(kinozalBar('/download.php?id=2161687'));
assert.strictEqual(downloadRow.type, 'video');
assert.strictEqual(downloadRow.url, 'torrent:browse:/download.php?id=2161687');
const loginRow = kinozalWatch(kinozalBar('/login.php?to=/details.php?id=2161687'));
assert.strictEqual(loginRow.type, 'account');
assert.strictEqual(loginRow.url.indexOf('null'), -1);
const missingRow = kinozalWatch('<h1>Title</h1><a href="/download.php?id=1">no table</a>');
assert.notStrictEqual(missingRow.url, 'torrent:browse:null');
assert.strictEqual(missingRow.type, 'notice');
assert.strictEqual(missingRow.url, '');

const details = '<p><b>Аудио:</b>Before tabs<br></p>' +
    '<div id="tabs"><b>Качество:</b>Хорошее<br><p>Ёж</p></div>' +
    '<div>Fixture padding</div>'.repeat(800);
const detailBytes = Buffer.from(Array.from(details, ch => {
    if (ch === 'Ё') return 0xa8;
    const code = ch.charCodeAt(0);
    return code >= 0x410 ? code - 0x410 + 0xc0 : code;
}));
const detailContext = vm.createContext({
    Plugin: {id: 'KinoZal.TV', manifest: '{}', path: ''},
    __movianHttp: () => ({status: 200, headers: 'Content-Type: text/html; charset=windows-1251',
        body: detailBytes.toString('latin1'), bytes: detailBytes})
});
vm.runInContext(host, detailContext);
vm.runInContext(String.raw`
    require('movian/service').create('KinoZal', 'kz', 'video', true);
    var exec = RegExp.prototype.exec;
    RegExp.prototype.exec = function (text) {
        if (this.source.indexOf('<b>Аудио:') >= 0)
            throw new Error('Missing optional field reached the regexp executor');
        return exec.call(this, text);
    };
    new (require('movian/page').Route)('KinoZal.TV:index:fixture', function (page) {
        var text = require('movian/http').request('https://mirror.example/details.php?id=1').toString();
        var quality = text.match(/<div[\s\S]*?id="tabs">[\s\S]*?<b>Качество:<\/b>([\s\S]*?)<br/);
        var audio = text.match(/<div[\s\S]*?id="tabs">[\s\S]*?<b>Аудио:<\/b>([\s\S]*?)<br/);
        page.metadata.title = quality[1] + ' ' + text.match(/<p>(Ёж)<\/p>/)[1];
        if (audio) throw new Error('Audio before tabs was matched');
    });`, detailContext);
assert.strictEqual(detailContext.openPluginPage('KinoZal.TV:index:fixture').title, 'Хорошее Ёж');

function kinozalSettings(saved) {
    const ctx = vm.createContext({
        Plugin: {id: 'KinoZal.TV', manifest: '{}', path: ''},
        __movianKinozalPrimaryHost: 'primary.example',
        __movianLoadOption: key => saved[key],
        __movianReadStore: () => "", __movianSaveStore: () => true
    });
    vm.runInContext(host, ctx);
    vm.runInContext(`
        var settings = require('movian/settings').globalSettings();
        var domain0, selected;
        settings.createString('domain0', 'Primary', 'https://old.example',
            function (value) { domain0 = value; });
        settings.createMultiOpt('domain', 'Mirror', [
            [domain0, domain0, true], ['https://old.example', 'Old mirror']
        ], function (value) { selected = value; });`, ctx);
    const items = ctx.openPluginPage('#settings').items;
    return {selected: ctx.selected, next: items.find(item => item.type === 'option').url};
}
assert.deepStrictEqual(kinozalSettings({}),
    {selected: 'https://primary.example', next: 'domain=https://old.example'});
assert.deepStrictEqual(kinozalSettings({domain: 'https://old.example'}),
    {selected: 'https://old.example', next: 'domain=xdomain0'});
assert.deepStrictEqual(kinozalSettings({domain: 'xdomain0', domain0: 'custom.example'}),
    {selected: 'https://custom.example', next: 'domain=https://old.example'});

if (process.argv[2]) {
    const read = name => require('child_process').execFileSync('unzip', ['-p', process.argv[2], name], {encoding:'utf8'});
    const script = read('RuTor.org.js'), manifest = read('plugin.json');
    const listing = '<div id="index"><h2>Fixture</h2>' +
        Array.from({length: 20}, (_, i) =>
            '<tr class="gai"><td>Today</td><a href="/download/' + i + '">File</a>' +
            '<a href="#">Info</a><a href="/release/' + i + '">Demo</a>' +
            '<td align="right">1 MB</td><span>&nbsp;2</span><span>&nbsp;1</span></tr>'
        ).join('') + '</table><!-- bottom banner -->';
    const rows = walk(script, manifest, '', listing);
    const search = rows.find(url => url === 'RuTor.org:search:');
    assert(search);
    const results = walk(script, manifest, search + 'Big Buck Bunny', listing);
    assert.strictEqual(results.filter(url => url.startsWith('RuTor.org:indexItem:')).length, 20);
    const releases = rows.filter(url => url.startsWith('RuTor.org:indexItem:'));
    assert.strictEqual(new Set(releases).size, 20);
    const details = '<td class="header">Категория</td><td><a href="#">Demo</a></td>' +
        ['Раздают', 'Качают', 'Размер', 'Добавлен'].map(label =>
            '<td class="header">' + label + '</td><td>1</td>').join('');
    const links = walk(script, manifest, releases[19], details);
    assert(links.some(link => /^torrent:browse:https?:\/\/[^/]+\/download\/19$/.test(link)));
    console.log('Offline RuTor rows', rows.length, 'releases', releases.length, 'last browse link OK');
}
console.log('Plugin row tests passed');

// Real API-v2 pages from the official Online TV reference use page.type,
// page.source and videoparams; selecting each source must reach a player row.
function streamPage(body) {
    const ctx = vm.createContext({Plugin:{manifest:'{}',id:'fixture',path:''},
      __movianReadStore:()=>'',__movianSaveStore:()=>true,__movianLoadOption:()=>undefined});
    vm.runInContext(host, ctx);
    vm.runInContext("require('movian/service').create('Stream','stream','video',true); new (require('movian/page').Route)('stream',function(page){" + body + "});",ctx);
    return JSON.parse(JSON.stringify(ctx.openPluginPage('stream').items));
}
const vp = 'videoparams:' + JSON.stringify({title:'QA',sources:[
    {url:'http://192.0.2.15/video.mp4'},
    {url:'https://example.test/live?x=1',mimetype:'application/x-mpegURL'},
    {url:'file:///etc/passwd'},
    {url:'https://user:pass@example.test/private.mp4'},
    {url:'https://example.test/'+'A'.repeat(1020)}]});
const streamRows = streamPage('page.type="video"; page.source='+JSON.stringify(vp)+';');
assert.deepStrictEqual(streamRows.map(x=>[x.type,x.url]),[
    ['stream','http://192.0.2.15/video.mp4'],['stream','hls:https://example.test/live?x=1']]);
assert.strictEqual(streamPage('page.appendItem("hlsv:http://192.0.2.15/live.m3u8","video",{title:"Live"});')[0].url,'hls:http://192.0.2.15/live.m3u8');
assert.strictEqual(streamPage('page.redirect('+JSON.stringify(vp)+');')[0].type,'stream');
assert.strictEqual(streamPage('page.type="video";page.source="videoparams:{bad";')[0].type,'notice');
assert.strictEqual(streamPage('page.appendItem("http://192.0.2.15/clip","video",{headers:{Cookie:"private"}});')[0].type,'notice');
assert.strictEqual(streamPage('page.appendItem("torrent:browse:https://example.test/file.torrent","video",{});')[0].type,'video');
console.log('Standard page.source, videoparams, direct HLS, redirects, bounds and header refusal passed');
const qaCtx=vm.createContext({
    Plugin:{manifest:'{}',id:'movian-ps5-samples',path:''},
    __movianReadStore:()=>'',__movianSaveStore:()=>true,
    __movianLoadOption:key=>key==='qa_base'?'http://192.0.2.15:19081':undefined,
    __movianHttp:url=>{
        assert.strictEqual(url,'http://192.0.2.15:19081/playlist.m3u');
        return {status:200,headers:'Content-Type: text/plain',body:'#EXTM3U\n#EXTINF:-1,QA HLS\nhttp://192.0.2.15:19081/hls/stream.m3u8\n#EXTINF:-1,QA MP4\nhttp://192.0.2.15:19081/qa.mp4\n'};
    }
});
vm.runInContext(host,qaCtx);
vm.runInContext(fs.readFileSync('app/assets/plugins/local-samples/plugin.js','utf8'),qaCtx);
const qaRows=JSON.parse(JSON.stringify(qaCtx.openPluginPage('movian-ps5-samples:stream-qa').items));
assert.deepStrictEqual(qaRows.map(r=>r.type),['stream','stream','video','video']);
assert.strictEqual(qaRows[3].url,'torrent:browse:http://192.0.2.15:19081/fixture.torrent');
assert.strictEqual(qaRows[0].url,'hls:http://192.0.2.15:19081/hls/stream.m3u8');
assert.strictEqual(qaCtx.openPluginPage('movian-ps5-samples:route-hls').items[0].type,'stream');
console.log('Opt-in M3U scrape and page.source QA plugin routes passed');
assert.strictEqual(streamPage('var item=page.appendItem("http://192.0.2.15/video","video",{title:require("native/string").entityDecode("A &amp; B")});item.addOptAction("optional",function(){throw Error("must not execute");});')[0].title,'A & B');
assert.strictEqual(streamPage('var XML=require("showtime/xml");page.appendItem("http://192.0.2.15/clip","video",{title:"Independent route"});')[0].type,'stream');
