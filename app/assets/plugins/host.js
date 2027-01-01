(function (global) {
    'use strict';
    var routes = [];
    var service;
    var inspectors = [];
    var itemHooks = [];
    var options = [];
    var notice = '';
    var consent = false;
    var loadOption = global.__movianLoadOption;
    var nativeHttp = global.__movianHttp;
    var nativeRecentYear = global.__movianRecentYear;
    var nativeReadStore = global.__movianReadStore;
    var nativeSaveStore = global.__movianSaveStore;
    var nativeParseHtml = global.__movianParseHtml;
    var nativeImportTorrent = global.__movianImportTorrent;
    var loadZipModule = global.__movianLoadZipModule;
    var importedModules = Object.create(null);
    var stores = Object.create(null);
    // Only the synchronous route currently being evaluated is live.
    var activePageRoot = null;
    // KinoZal.TV 0.1.3.10 drops the watch href when the download bar has no <img>.
    var lastKinozalDetails = '';

    function openStore(name) {
        name = String(name);
        if (!/^[A-Za-z0-9_.-]{1,63}$/.test(name) || name === '.' || name === '..')
            throw new Error('Invalid plugin store name');
        if (stores[name]) return stores[name].value;
        if (Object.keys(stores).length >= 8) throw new Error('Too many plugin stores');
        var raw = nativeReadStore(name), value = {};
        if (raw) {
            try { value = JSON.parse(raw) || {}; } catch (_) {}
        }
        if (typeof value !== 'object' || Array.isArray(value)) value = {};
        stores[name] = {value: value, original: JSON.stringify(value)};
        return value;
    }

    // Native KV is private to the executing plugin, not the global Movian
    // database. Tuple keys are data only (never file paths or URLs to fetch).
    // Use the existing atomic 32 KiB plugin store and route completion flush.
    var kvStoreName = '.movian-kv-v1';
    function kvKey(url, domain, key) {
        if (typeof url !== 'string' || url.length > 2048 ||
            typeof domain !== 'string' || domain.length > 128 ||
            typeof key !== 'string' || !key || key.length > 128)
            throw new Error('Invalid plugin KV key');
        return JSON.stringify([url, domain, key]);
    }
    function kvGet(url, domain, key) {
        var name = kvKey(url, domain, key), table = openStore(kvStoreName);
        return Object.prototype.hasOwnProperty.call(table, name) && typeof table[name] === 'string'
            ? table[name] : undefined;
    }
    // Duktape strings encode UTF-16 surrogate units separately. Count their
    // maximum native byte size rather than relying on JS string length.
    function kvBytes(text) {
        var bytes = 0;
        for (var i = 0; i < text.length; ++i) {
            var code = text.charCodeAt(i);
            bytes += code < 128 ? 1 : code < 2048 ? 2 : 3;
        }
        return bytes;
    }
    var kvstore = {
        getString: function (url, domain, key, fallback) {
            var value = kvGet(url, domain, key);
            return value === undefined ? (fallback === undefined ? '' : fallback) : value;
        },
        getInteger: function (url, domain, key, fallback) {
            var value = kvGet(url, domain, key);
            if (value === undefined || !/^-?[0-9]+$/.test(value)) return fallback;
            var number = Number(value);
            return Math.abs(number) <= 9007199254740991 ? number : fallback;
        },
        getBoolean: function (url, domain, key, fallback) {
            var value = kvGet(url, domain, key);
            if (value === 'true' || value === '1') return true;
            if (value === 'false' || value === '0') return false;
            return fallback;
        },
        set: function (url, domain, key, value) {
            var name = kvKey(url, domain, key);
            if (typeof value !== 'string' && typeof value !== 'boolean' &&
                (typeof value !== 'number' || Math.floor(value) !== value || Math.abs(value) > 9007199254740991))
                throw new Error('Invalid plugin KV value');
            var table = openStore(kvStoreName);
            var present = Object.prototype.hasOwnProperty.call(table, name), previous = table[name];
            if (!present && Object.keys(table).length >= 256)
                throw new Error('Too many plugin KV entries');
            var written = String(value);
            if (kvBytes(written) > 32768) throw new Error('Plugin KV value too large');
            table[name] = written;
            if (kvBytes(JSON.stringify(table)) > 32768) {
                if (present) table[name] = previous;
                else delete table[name];
                throw new Error('Plugin KV store too large');
            }
        }
    };

    // Standard API-v2 video handoffs: expose bounded HTTP(S) sources as
    // individual playable rows, not a raw JSON string truncated by the C bridge.
    function streamRows(uri, title, mime) {
        var params = null, sources, rows = [], badHeaders = false;
        if (typeof uri !== 'string') return rows;
        if (uri.indexOf('videoparams:') === 0) {
            try { params = JSON.parse(uri.slice(12)); } catch (_) { return rows; }
            if (!params || !Array.isArray(params.sources) || params.sources.length > 32) return rows;
            sources = params.sources;
            title = params.title || title;
            badHeaders = !!(params.headers || params.httpHeaders || params.http_headers);
        } else sources = [{url: uri, mimetype: mime}];
        sources.slice(0, 8).forEach(function(source) {
            if (!source || typeof source.url !== 'string') return;
            var url = source.url;
            var hls = /^(hls|hlsv):/.test(url) || /\.m3u8(?:[?#]|$)/i.test(url) ||
                /mpegurl/i.test(String(source.mimetype || mime || ''));
            url = url.replace(/^(hls|hlsv):/, '');
            // Do not leak credentials or silently forward unsupported player headers.
            if (!/^https?:\/\/[^\/?#@]+(?:[\/?]|$)/.test(url) ||
                /[\x00-\x20\x7f-\uffff\\#]/.test(url) || url.length > 1019) return;
            if (badHeaders || source.headers || source.httpHeaders || source.http_headers || source.cookies) {
                rows.push({url: '', type: 'notice', title: 'Stream requires unsupported request headers'});
                return;
            }
            rows.push({url: (hls ? 'hls:' : '') + url, type: 'stream',
                title: richText(title || 'Play video') + (sources.length > 1 ? ' [' + (rows.length+1) + ']' : '')});
        });
        return rows;
    }
    function finishPage(page) {
        Object.keys(stores).forEach(function (name) {
            var next = JSON.stringify(stores[name].value);
            if (next !== stores[name].original && !nativeSaveStore(name, next))
                throw new Error('Could not save plugin store');
        });
        return page;
    }

    function richText(value) {
        if (value && typeof value.toRichString === 'function')
            value = value.toRichString();
        return entityDecode(String(value || '').replace(/<[^>]*>/g, ''));
    }
    function entityDecode(value) {
        var named = {amp: '&', quot: '"', apos: "'", lt: '<', gt: '>', nbsp: ' '};
        return String(value || '').replace(
            /&(#x[0-9a-f]+|#\d+|amp|quot|apos|lt|gt|nbsp);/ig,
            function (match, key) {
                if (key[0] !== '#') return named[key.toLowerCase()] || match;
                var hex = key[1].toLowerCase() === 'x';
                var code = parseInt(key.slice(hex ? 2 : 1), hex ? 16 : 10);
                return code > 0 && code <= 65535 ? String.fromCharCode(code) : match;
            });
    }
    global.RichText = function (value) { this.value = richText(value); };
    global.RichText.prototype.toString = function () { return this.value; };

    function parsedUrl(value) {
        var match = /^(https?:)\/\/([^/?#]+)([^#]*)/i.exec(value);
        if (!match) throw new Error('Invalid HTTP URL');
        var path = match[3] || '/';
        var q = path.indexOf('?');
        return {protocol: match[1], host: match[2], hostname: match[2],
                origin: match[1] + '//' + match[2], path: path,
                pathname: q < 0 ? path : path.slice(0, q), search: q < 0 ? '' : path.slice(q)};
    }

    function descendants(node, match, first) {
        var pending = (node.children || []).slice().reverse(), found = [];
        while (pending.length) {
            var child = pending.pop(), list = child.children || [];
            if (child.type === 1 && match(child)) {
                if (first) return new HtmlNode(child);
                found.push(new HtmlNode(child));
            }
            for (var i = list.length - 1; i >= 0; --i) pending.push(list[i]);
        }
        return first ? null : found;
    }

    function attribute(node, name) {
        var list = node.attributes || [];
        for (var i = 0; i < list.length; ++i)
            if (list[i].name === name) return list[i];
        return null;
    }

    function HtmlNode(node) { this._node = node; }
    Object.defineProperties(HtmlNode.prototype, {
        nodeName: {get: function () { return this._node.name.toLowerCase(); }},
        nodeType: {get: function () { return this._node.type; }},
        children: {get: function () {
            return (this._node.children || []).filter(function (node) { return node.type === 1; })
                .map(function (node) { return new HtmlNode(node); });
        }},
        attributes: {get: function () {
            var node = this._node, list = (node.attributes || []).slice();
            list.getNamedItem = function (name) { return attribute(node, String(name).toLowerCase()); };
            return list;
        }},
        textContent: {get: function () {
            if (this._node.text !== undefined) return this._node.text;
            var pending = (this._node.children || []).slice().reverse(), chunks = [];
            while (pending.length) {
                var node = pending.pop(), children = node.children || [];
                if (node.type === 3) chunks.push(node.text);
                for (var i = children.length - 1; i >= 0; --i) pending.push(children[i]);
            }
            return chunks.join('');
        }}
    });
    HtmlNode.prototype.getElementById = function (id) {
        return descendants(this._node, function (node) {
            var attr = attribute(node, 'id');
            return attr && attr.value === String(id);
        }, true);
    };
    HtmlNode.prototype.getElementByClassName = function (classes) {
        var wanted = String(classes).trim().split(/\s+/);
        if (!wanted[0]) return [];
        return descendants(this._node, function (node) {
            var attr = attribute(node, 'class');
            if (!attr) return false;
            var values = attr.value.split(/\s+/);
            return wanted.every(function (word) { return values.indexOf(word) >= 0; });
        }, false);
    };
    HtmlNode.prototype.getElementByTagName = function (tag) {
        tag = String(tag).toLowerCase();
        return descendants(this._node, function (node) {
            return tag === '*' || tag === node.name.toLowerCase();
        }, false);
    };
    HtmlNode.prototype.getElementsByClassName = HtmlNode.prototype.getElementByClassName;
    HtmlNode.prototype.getElementsByTagName = HtmlNode.prototype.getElementByTagName;

    function decodeCyrillic(bytes) {
        var map = 'ЂЃ‚ѓ„…†‡€‰Љ‹ЊЌЋЏђ‘’“”•–—�™љ›њќћџ ЎўЈ¤Ґ¦§Ё©Є«¬­®Ї°±Ііґµ¶·ё№є»јЅѕї';
        var chunks = [];
        for (var start = 0; start < bytes.length; start += 256) {
            var codes = new Array(Math.min(256, bytes.length - start));
            for (var i = 0; i < codes.length; ++i) {
                var ch = bytes[start + i];
                codes[i] = ch < 128 ? ch : ch < 192 ? map.charCodeAt(ch - 128) : 0x0410 + ch - 192;
            }
            chunks.push(String.fromCharCode.apply(null, codes));
        }
        return chunks.join('');
    }

    function responseText(response, contentType) {
        var charset = /charset\s*=\s*["']?(?:windows-1251|cp1251)/i;
        return charset.test(contentType || '') || charset.test(response.body.slice(0, 3072))
            ? decodeCyrillic(response.bytes) : response.body;
    }

    function decodeUtf8(bytes) {
        var escaped = '', chunks = [];
        for (var i = 0; i < bytes.length; ++i) {
            var ch = typeof bytes === 'string' ? bytes.charCodeAt(i) : bytes[i];
            if (typeof ch !== 'number' || ch < 0 || ch > 255 || ch % 1)
                throw new Error('Expected byte data');
            escaped += '%' + ('0' + ch.toString(16)).slice(-2);
            if ((i & 1023) === 1023) {
                chunks.push(escaped);
                escaped = '';
            }
        }
        chunks.push(escaped);
        return decodeURIComponent(chunks.join(''));
    }

    function multiOption(id, title, choices, changed, items, type) {
        if (!choices || !choices.length) return;
        var stored = loadOption(id);
        function choiceKey(choice) {
            if (Plugin.id === 'KinoZal.TV' && id === 'domain') {
                // In 0.1.3.10 the first choice is the configurable domain0 URL.
                if (choice === choices[0] && choice[2] && /^https?:\/\//.test(choice[0]))
                    return 'xdomain0';
                if (choice[1] === 'Домен #1') return 'xdomain0';
                if (choice[1] === 'Домен #X') return 'xdomainx';
            }
            return String(choice[0]);
        }
        var index = 0;
        for (var i = 0; i < choices.length; ++i) {
            if (typeof stored === 'undefined' ? choices[i][2] :
                choiceKey(choices[i]) === stored || String(choices[i][0]) === stored) {
                index = i;
                break;
            }
        }
        if (changed) changed(choices[index][0]);
        if (items.length < 16)
            items.push({title: title, type: type,
                        url: id + '=' + choiceKey(choices[(index + 1) % choices.length]),
                        detail: String(choices[index][1])});
    }

    // API-v2 globalSettings.createInt. A controller activation cycles the
    // declared bounded integer range; the same existing option assignment
    // persists the selected value and the plugin's next VM invokes callback.
    // No arrays proportional to the range, no native filesystem APIs.
    function integerOption(id, title, initial, min, max, step, unit, changed, items) {
        function int32(value) {
            return typeof value === 'number' && isFinite(value) &&
                Math.floor(value) === value && value >= -2147483648 && value <= 2147483647;
        }
        if (typeof id !== 'string' || !/^[A-Za-z0-9_.-]{1,63}$/.test(id) ||
            id === '.' || id === '..' || !int32(initial) || !int32(min) ||
            !int32(max) || !int32(step) || step <= 0 || min > max)
            throw new Error('Invalid plugin integer setting');
        var value = Math.max(min, Math.min(max, initial));
        var stored = loadOption(id);
        if (typeof stored === 'string' && /^-?[0-9]{1,10}$/.test(stored)) {
            var n = Number(stored);
            if (int32(n) && n >= min && n <= max) value = n;
        }
        if (typeof changed === 'function') changed(value);
        if (items.length >= 16) return;
        var detail = String(value) + (unit === undefined || unit === null || unit === ''
            ? '' : ' ' + richText(unit).slice(0, 40));
        if (min === max) {
            items.push({title: richText(title), type: 'notice', url: '', detail: detail});
            return;
        }
        var next = value >= max ? min : Math.min(max, value + step);
        items.push({title: richText(title), type: 'option', url: id + '=' + next, detail: detail});
    }

    function query(values) {
        if (typeof values === 'string') return values;
        return Object.keys(values || {}).map(function (key) {
            return encodeURIComponent(key) + '=' + encodeURIComponent(String(values[key]));
        }).join('&');
    }

    // API-v2 accepts a sync return or error-first callback. Native HTTP
    // executes on the existing plugin job worker, and the VM is replayed
    // for pagination, so complete callback requests within this invocation.
    // Transport errors reach the callback once; callback errors propagate.
    function httpRequest(url, ctrl, callback) {
        if (typeof ctrl === 'function') { callback = ctrl; ctrl = {}; }
        if (typeof callback !== 'function') return httpRequestSync(url, ctrl);
        var response = null, failure = null;
        try { response = httpRequestSync(url, ctrl); }
        catch (error) { failure = error; }
        callback(failure, response);
    }

    // Two known KinoZal versions hardcode the release year in category routes.
    // Update only the exact empty-query recent-film/series route and browse
    // parameter. Preserve explicit searches, unknown versions and other sites.
    function kinozalRecentYear(url, post) {
        if (post || Plugin.id !== 'KinoZal.TV' || !activePageRoot ||
            !/^KinoZal\.TV:(nfilms|films|serials):$/.test(activePageRoot.url)) return url;
        var version;
        try { version=JSON.parse(Plugin.manifest).version; } catch (_) { return url; }
        var old=version==='0.1.3.10'?'2021':version==='0.1.7'?'2026':'';
        if (!old || !/^https:\/\/[^/?#]+\/browse\.php\?/.test(url)) return url;
        // Snapshot from native time() using bounded UTC arithmetic; never ask
        // Duktape Date to enter its platform timezone/conversion callbacks.
        var year=nativeRecentYear;
        if (typeof year!=='number' || year<2020 || year>2100 ||
            year!==(year|0) || year<=Number(old) || url.indexOf('#')>=0) return url;
        // Strict empty query, exactly one year key. No dynamic regex, and no
        // modification of explicitly searched years or other URL parameters.
        var q=url.indexOf('?'), fields=url.slice(q+1).split('&'), idx=-1, search=0;
        for(var i=0;i<fields.length;++i) {
            if(fields[i].indexOf('s=')===0) {
                if(fields[i]!=='s=' || ++search!==1) return url;
            }
            if(fields[i].indexOf('d=')===0) {
                if(fields[i]!=='d='+old || idx!==-1) return url;
                idx=i;
            }
        }
        if(idx<0 || search!==1) return url;
        fields[idx]='d='+String(year);
        return url.slice(0,q+1)+fields.join('&');
    }
    function httpRequestSync(url, ctrl) {
        ctrl = ctrl || {};
        url = String(url);
        var args = query(ctrl.args);
        if (args) url += (url.indexOf('?') < 0 ? '?' : '&') + args;
        var headers = Object.create(null);
        var requestHeaders = ctrl.headers || {};
        Object.keys(requestHeaders).forEach(function (key) {
            headers[key.toLowerCase()] = String(requestHeaders[key]);
        });
        inspectors.forEach(function (entry) {
            if (entry.pattern.test(url)) entry.handler({
                url: url,
                setHeader: function (key, value) { headers[String(key).toLowerCase()] = String(value); }
            });
        });
        var post = String(ctrl.method || (ctrl.postdata ? 'POST' : 'GET')).toUpperCase();
        url = kinozalRecentYear(url, post !== 'GET');
        if (post !== 'GET' && post !== 'POST') throw new Error('Unsupported HTTP method');
        var body = post === 'POST' ? query(ctrl.postdata) : '';
        if (post === 'POST' && !headers['content-type'])
            headers['content-type'] = 'application/x-www-form-urlencoded';
        var flat = [];
        Object.keys(headers).forEach(function (key) { flat.push(key, headers[key]); });
        var response = nativeHttp(url, post === 'POST', flat, body);
        var original = parsedUrl(url);
        for (var hop = 0; !ctrl.noFollow && post === 'GET' && hop < 3; ++hop) {
            var location = /^location:\s*([^\r\n]+)/im.exec(response.headers);
            if (!/^(301|302|303|307|308)$/.test(response.status) || !location) break;
            var old = parsedUrl(url);
            var next = location[1].trim().split('#')[0];
            if (!next) break;
            if (next.indexOf('//') === 0) next = old.protocol + next;
            else if (next[0] === '/') next = old.origin + next;
            else if (next[0] === '?') next = old.origin + old.pathname + next;
            else if (!/^[a-z][a-z\d+.-]*:/i.test(next))
                next = old.origin + old.pathname.replace(/[^/]*$/, '') + next;
            if (!/^https:\/\//i.test(next) || next === url) break;
            url = next;
            response = nativeHttp(url, false, parsedUrl(url).origin === original.origin ? flat : [], '');
        }
        var all = [], map = Object.create(null), lower = Object.create(null);
        response.headers.split(/\r?\n/).forEach(function (line) {
            var colon = line.indexOf(':');
            if (colon < 1) return;
            var key = line.slice(0, colon), value = line.slice(colon + 1).trim();
            all.push(key, value);
            map[key] = value;
            lower[key.toLowerCase()] = value;
        });
        if (!ctrl.noFail && response.status >= 400) throw new Error('HTTP ' + response.status);
        var built = {statuscode: response.status, allheaders: all, headers: map, headers_lc: lower,
                bytes: response.bytes,
                toString: function () { return responseText(response, lower['content-type']); }};
        if (Plugin.id === 'KinoZal.TV' && url.indexOf('details.php') >= 0)
            lastKinozalDetails = built.toString();
        return built;
    }

    var settings = {
        globalSettings: function () { return settings; },
        createInfo: function () {},
        createDivider: function () {},
        createAction: function (id, title) {
            if (Plugin.id === 'KinoZal.TV' && /_login$/.test(id))
                options.push({title: 'Sign in to KinoZal.TV', type: 'account',
                              url: id, detail: 'Session only · selected HTTPS domain'});
            else
                options.push({title: title, type: 'notice', detail: 'Action unavailable'});
        },
        createString: function (id, title, initial, changed) {
            var value = loadOption(id);
            if (Plugin.id === 'KinoZal.TV' && id === 'domain0') {
                var fullUrl = /^https?:\/\//.test(initial);
                if (typeof value === 'undefined') value = global.__movianKinozalPrimaryHost || initial;
                if (fullUrl && value.indexOf('://') === -1) value = 'https://' + value;
            }
            if (typeof value === 'undefined') value = initial;
            if (changed) changed(value);
            if (id !== 'userCookie') options.push({title: title, type: 'text',
                                                url: id + '=', detail: String(value)});
        },
        createBool: function (id, title, initial, changed) {
            var current = loadOption(id);
            var value = typeof current === 'undefined' ? !!initial : current === '1';
            if (changed) changed(value);
            options.push({title: title, type: 'option', url: id + '=' + (value ? '0' : '1'),
                          detail: value ? 'On' : 'Off'});
        },
        createMultiOpt: function (id, title, choices, changed) {
            multiOption(id, title, choices, changed, options, 'option');
        },
        createInt: function (id, title, initial, min, max, step, unit, changed) {
            integerOption(id, title, initial, min, max, step, unit, changed, options);
        }
    };

    var modules = {
        'movian/service': {
            create: function (title, url, type, enabled) {
                if (typeof type === 'undefined' &&
                    (typeof url === 'undefined' || typeof url === 'boolean'))
                    return openStore(title);
                if (!service && enabled) {
                    service = {title: title, url: url, type: type};
                    return service;
                }
            }
        },
        'movian/page': {
            Route: function (pattern, handler) {
                routes.push({pattern: new RegExp('^' + pattern + '$'), handler: handler});
            },
            Searcher: function () {}
        },
        'movian/settings': settings,
        'movian/store': {create: openStore},
        'native/kvstore': kvstore,
        'movian/itemhook': {
            create: function (config) {
                if (itemHooks.length === 8 || typeof config.handler !== 'function')
                    throw new Error('Invalid plugin item action');
                var index = itemHooks.push(config) - 1;
                return {destroy: function () { itemHooks[index] = null; }};
            }
        },
        'native/string': {
            entityDecode: entityDecode,
            isUtf8: function (value) {
                try { decodeUtf8(value); return true; } catch (_) { return false; }
            },
            utf8FromBytes: function (value, encoding) {
                if (/^(windows-1251|cp1251)$/i.test(encoding || '')) {
                    if (typeof value === 'string')
                        value = value.split('').map(function (ch) { return ch.charCodeAt(0); });
                    return decodeCyrillic(value);
                }
                return decodeUtf8(value);
            }
        },
        'native/io': {
            httpInspectorCreate: function (pattern, handler) {
                if (inspectors.length < 8) inspectors.push({pattern: new RegExp(pattern), handler: handler});
            },
            httpReq: httpRequest
        },
        'movian/http': {request: httpRequest},
        'native/popup': {
            getAuthCredentials: function () { return null; },
            message: function (text, ok, question) {
                notice = String(text);
                consent = !!question;
                return false;
            }
        },
        // Deliberately do not advertise createRoot/custom GLW or live
        // global property access. Route-local liveness is supported.
        'movian/prop': {isZombie: function (root) { return !root || root !== activePageRoot; }},
        // Optional XML imports should not prevent a plugin's unrelated M3U
        // routes from loading. Actual XML parsing fails explicitly if invoked.
        'movian/xml': {parse: function () { throw new Error('XML playlist parsing unavailable'); }},
        'movian/html': {parse: function (html) {
            if (!nativeParseHtml) throw new Error('HTML parser unavailable in this build');
            var document = new HtmlNode(nativeParseHtml(String(html)));
            return {document: document, root: document.getElementByTagName('html')[0]};
        }},
        'url': {parse: parsedUrl}
    };
    global.console = { log: function () {}, warn: function () {}, error: function () {} };
    function requireFrom(name, parent) {
        if (loadZipModule && /^\.\.?\//.test(name)) {
            var parts = parent.split('/');
            parts.pop();
            name.split('/').forEach(function (part) {
                if (!part || part === '.') return;
                if (part === '..') {
                    if (!parts.length) throw new Error('Plugin module path leaves its ZIP');
                    parts.pop();
                } else {
                    parts.push(part);
                }
            });
            var path = parts.join('/');
            if (!/\.js$/.test(path)) path += '.js';
            if (importedModules[path]) return importedModules[path].exports;
            if (Object.keys(importedModules).length >= 32) throw new Error('Too many ZIP modules');
            var source = loadZipModule(path);
            if (typeof source !== 'string') throw new Error('Unavailable ZIP module: ' + path);
            var module = importedModules[path] = {exports: {}};
            try {
                new Function('require', 'module', 'exports', source)(
                    function (child) { return requireFrom(child, path); }, module, module.exports);
            } catch (error) {
                delete importedModules[path];
                throw error;
            }
            return module.exports;
        }
        if (name.indexOf('showtime/') === 0)
            name = 'movian/' + name.slice(9);
        if (!Object.prototype.hasOwnProperty.call(modules, name))
            throw new Error('Unavailable plugin module: ' + name);
        return modules[name];
    }
    global.require = function (name) { return requireFrom(name, ''); };
    function kinozalHrefParts(href) {
        var path = href;
        if (/^\/\//.test(href) || /^[a-z][a-z\d+.-]*:/i.test(href)) {
            var absolute = /^(?:[a-z][a-z\d+.-]*:)?\/\/[^/?#]*([^#]*)/i.exec(href);
            path = absolute && absolute[1] ? absolute[1] : '/';
        }
        var hash = path.indexOf('#');
        if (hash >= 0) path = path.slice(0, hash);
        var queryAt = path.indexOf('?');
        return queryAt < 0 ? {path: path, href: path}
                           : {path: path.slice(0, queryAt), href: path};
    }

    function runKinozalDetails(handler, args) {
        // KinoZal.TV 0.1.3.10 scans from every <div or <table when an optional
        // field is absent. Check the required literals in order before Duktape
        // runs these particular expressions, and let it produce any captures.
        var gap = '[\\s\\S]*?', capture = '(' + gap + ')';
        var tabs = '<div' + gap + 'id="tabs">' + gap;
        var required = Object.create(null);
        ['Качество', 'Видео', 'Аудио', 'Размер', 'Продолжительность', 'Перевод'].forEach(function (field) {
            var start = '<b>' + field + ':';
            var translation = field === 'Перевод';
            required[tabs + start + '<\\/b>' + (translation ? '(' + gap + '>)' : capture + '<br')] =
                ['<div', 'id="tabs">', start + '</b>', translation ? '>' : '<br'];
        });
        required['<table' + gap + 'class="w100p"' + gap + '<a href="' + capture + '"' + gap + '<img'] =
            ['<table', 'class="w100p"', '<a href="', '"', '<img'];
        var match = String.prototype.match;
        String.prototype.match = function (pattern) {
            var parts = pattern instanceof RegExp && !pattern.global && !pattern.ignoreCase && required[pattern.source];
            if (parts) {
                var offset = 0;
                for (var i = 0; i < parts.length; ++i) {
                    var found = this.indexOf(parts[i], offset);
                    if (found < 0) return null;
                    offset = found + parts[i].length;
                }
            }
            return match.call(this, pattern);
        };
        try {
            handler.apply(null, args);
        } finally {
            String.prototype.match = match;
        }
    }

    function openPluginPage(url) {
        lastKinozalDetails = '';
        if (url === '#settings')
            return finishPage({title: 'Plugin settings', items: options});
        if (!service)
            throw new Error('Plugin did not register a service');
        url = url || service.url;
        var context = /^#hooks:([^:]+):([\s\S]*)$/.exec(url);
        if (context) {
            var actions = [];
            itemHooks.forEach(function (hook, index) {
                if (hook && String(hook.itemtype) === context[1])
                    actions.push({title: richText(hook.title), icon: String(hook.icon || ''),
                                  type: 'hook', url: '#hook:' + index + ':' + context[1] + ':' + context[2]});
            });
            return finishPage({title: 'Item actions', items: actions,
                               notice: actions.length ? '' : 'This plugin has no actions for this item'});
        }
        var action = /^#hook:(\d+):([^:]+):([\s\S]*)$/.exec(url);
        if (action) {
            var hook = itemHooks[Number(action[1])], destination;
            if (!hook || String(hook.itemtype) !== action[2])
                throw new Error('Plugin item action unavailable');
            hook.handler({metadata: {title: action[3]}}, {
                openURL: function (target) { destination = String(target); }
            });
            if (!destination || destination[0] === '#') throw new Error('Plugin item action has no route');
            url = destination;
        }
        // Replay a route in a fresh VM, retaining just one window and a lookahead row.
        var windowMatch = /^#rows:([1-9][0-9]{0,5}):([\s\S]+)$/.exec(url);
        var offset = windowMatch ? Number(windowMatch[1]) : 0;
        if (windowMatch) url = windowMatch[2];
        var currentRoute = url;
        var next = /^#page:([1-3]):([\s\S]+)$/.exec(url);
        var pageNumber = next ? Number(next[1]) : 0;
        if (next) url = next[2];
        for (var i = 0; i < routes.length; i++) {
            var match = routes[i].pattern.exec(url);
            if (!match)
                continue;
            var items = [];
            var more = false, skip = pageNumber ? 0 : offset;
            var appendRow = function (row) {
                if (skip) --skip;
                else if (items.length < 17) items.push(row);
            };
            // Legacy plugins attach optional item menu actions to returned
            // handles. This port does not expose or execute those actions yet.
            function itemHandle() { return {addOptAction: function () {}}; }
            // Mirror route-local Page/model/root aliases without exposing
            // the console's native property tree or asynchronous GLW events.
            var model = {type: 'directory', metadata: {title: service.title}, loading: false};
            var root = {url: url, model: model, entries: 0};
            activePageRoot = root;
            var page = {
                root: root,
                model: model,
                options: {
                    createMultiOpt: function (id, title, choices, changed) {
                        var key = String(url) + '\0' + String(id), hash = 5381;
                        for (var j = 0; j < key.length; ++j)
                            hash = ((hash << 5) + hash) ^ key.charCodeAt(j);
                        var option = [];
                        multiOption('page-' + (hash >>> 0).toString(16), title, choices, changed, option, 'page-option');
                        if (option.length) appendRow(option[0]);
                    }
                },
                error: function (text) { if (!notice) notice = String(text); },
                haveMore: function (available) { more = !!available; },
                appendItem: function (uri, type, metadata) {
                    if (items.length < 17) {
                        // RuTor 0.3.3.5 prepends BASE_URL to scheme-relative download links.
                        var link = String(uri);
                        var rowType = String(type);
                        var title = richText(metadata && metadata.title || uri);
                        if (Plugin.id === 'RuTor.org')
                            link = link.replace(/^(torrent:browse:https?:\/\/)rutor\.info\/\/(d\.rutor\.info\/download\/[0-9]+)$/, '$1$2');
                        if (Plugin.id === 'KinoZal.TV' &&
                            (link === 'torrent:browse:null' || link === 'torrent:browse:undefined')) {
                            var found = /<table[^>]*class="[^"]*\bw100p\b[^"]*"[\s\S]*?<a href="([^"]+)"/i
                                .exec(lastKinozalDetails);
                            var href = found ? found[1].replace(/&amp;/g, '&') : '';
                            var parts = href ? kinozalHrefParts(href) : null;
                            if (parts && parts.path === '/download.php')
                                link = 'torrent:browse:' + parts.href;
                            else if (parts && parts.path === '/login.php') {
                                rowType = 'account';
                                link = 'sign-in';
                            } else {
                                rowType = 'notice';
                                link = '';
                                title = 'KinoZal download link missing';
                            }
                        }
                        var media = rowType === 'video' &&
                            /^(videoparams:|https?:\/\/|hlsv?:)/.test(link);
                        if (media) {
                            var choices = streamRows(link, title, metadata && metadata.mimetype);
                            if (metadata && (metadata.headers || metadata.httpHeaders || metadata.http_headers))
                                choices = [{url: '', type: 'notice', title: 'Stream requires unsupported request headers'}];
                            if (choices.length) choices.forEach(appendRow);
                            else appendRow({url: '', type: 'notice', title: 'No supported video source'});
                        } else appendRow({url: link, type: rowType, title: title,
                                    icon: String(metadata && metadata.icon || ''),
                                    detail: richText(metadata && (metadata.description || metadata.synopsis) || '')});
                    }
                    return itemHandle();
                },
                appendPassiveItem: function (type, data, metadata) {
                    var title = metadata && metadata.title || data;
                    if (typeof title === 'string')
                        appendRow({url: '', type: 'notice', title: title});
                    return itemHandle();
                },
                redirect: function (uri) { page.redirected = String(uri); }
            };
            Object.defineProperties(page, {
                type: {get: function () { return page.model.type; },
                       set: function (v) { page.model.type = v; }},
                metadata: {get: function () { return page.model.metadata; },
                           set: function (v) { page.model.metadata = v; }},
                loading: {get: function () { return page.model.loading; },
                          set: function (v) { page.model.loading = v; }},
                source: {get: function () { return root.source; },
                         set: function (v) { root.source = v; }},
                entries: {get: function () { return root.entries; },
                          set: function (v) { root.entries = v; }}
            });
            // API-v2 Page.paginator advertises another page on assignment and
            // returns whether more pages remain. Async callbacks instead set
            // haveMore explicitly, and take precedence on the original host.
            var paginator;
            Object.defineProperty(page, 'paginator', {
                get: function () { return paginator; },
                set: function (callback) { paginator = callback; more = typeof callback === 'function'; }
            });
            function hasPaginator() {
                return typeof page.asyncPaginator === 'function' || typeof page.paginator === 'function';
            }
            var args = [page].concat(match.slice(1));
            if (Plugin.id === 'KinoZal.TV' && url.indexOf('KinoZal.TV:index:') === 0)
                runKinozalDetails(routes[i].handler, args);
            else
                routes[i].handler.apply(null, args);
            for (var index = 0; index < pageNumber; ++index) {
                if (!more || !hasPaginator())
                    throw new Error('Plugin page no longer available');
                items.length = 0;
                more = false;
                skip = index + 1 === pageNumber ? offset : 0;
                if (typeof page.asyncPaginator === 'function') page.asyncPaginator();
                else more = !!page.paginator();
            }
            if (page.type === 'video' && page.source) {
                var playable = streamRows(String(page.source), String(page.metadata.title));
                if (playable.length) playable.forEach(appendRow);
                else appendRow({url: '', type: 'notice', title: 'No supported video source'});
            }
            if (consent && !offset) items.unshift({url: 'tosaccepted=1', type: 'consent', title: 'Accept plugin terms'});
            if (page.redirected && items.length >= 16) {
                items.push({}); // Defer descriptor import until its row is visible.
            } else if (page.redirected) {
                var embedded = 'torrent:browse:data:application/x-bittorrent;base64,';
                if (page.redirected.indexOf(embedded) === 0 && nativeImportTorrent) {
                    var title = nativeImportTorrent(page.redirected.slice(embedded.length));
                    appendRow({url: '#torrent-file', type: 'torrent-file', title: title});
                } else if (page.redirected.indexOf('videoparams:') === 0 ||
                           (page.type === 'video' && /^(https?:\/\/|hlsv?:)/.test(page.redirected))) {
                    var redirectedSources = streamRows(page.redirected, String(page.metadata.title));
                    if (redirectedSources.length) redirectedSources.forEach(appendRow);
                    else appendRow({url: '', type: 'notice', title: 'No supported video source'});
                } else {
                    appendRow({url: page.redirected, type: 'link', title: 'Open link'});
                }
            }
            var nextRoute = more && pageNumber < 3 && hasPaginator()
                ? '#page:' + (pageNumber + 1) + ':' + url : '';
            if (items.length > 16 || (items.length === 16 && nextRoute)) {
                items.length = 15;
                nextRoute = '#rows:' + (offset + (consent && !offset ? 14 : 15)) + ':' + currentRoute;
            }
            if (nextRoute) items.push({url: nextRoute, type: 'next', title: 'Next page'});
            var modelNotice = page.metadata.error || page.metadata.notice;
            return finishPage({title: richText(page.metadata.title), items: items,
                               notice: notice || (modelNotice ? richText(modelNotice) : '')});
        }
        throw new Error('Plugin route not found');
    }
    global.openPluginPage = function (url) {
        try { return openPluginPage(url); }
        finally { activePageRoot = null; }
    };
})(this);
