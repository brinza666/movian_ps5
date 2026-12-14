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
