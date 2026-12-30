// Shared mock for the installer page's Linux loader picker (used by the
// installer test suites). The page only needs a handful of DOM calls.
const PICKER_IDS = ['picker', 'payloadList', 'rescan', 'keepCurrent'];

function makeNode() {
  return { hidden: true, className: '', textContent: '', style: {}, children: [], disabled: false,
    focus() { this.focused = true; },
    appendChild(child) { this.children.push(child); return child; },
    getElementsByTagName() { return []; },
    set innerHTML(value) { this.children = []; },
    setAttribute(key, value) { this[key] = String(value); },
    removeAttribute(key) { delete this[key]; } };
}

// Adds the picker nodes to `nodes` and returns a document for the sandbox.
function pickerDocument(nodes) {
  for (const id of PICKER_IDS) nodes[id] = makeNode();
  nodes.picker.getElementsByTagName = () => [...nodes.payloadList.children, nodes.rescan, nodes.keepCurrent];
  return {
    getElementById: key => nodes[key],
    createElement: () => makeNode(),
    createTextNode: text => ({ textContent: text }),
    addEventListener() {},
  };
}

// Routes the installer's fetches. options.payloads overrides the scan result.
function routeFetch(options, requests, path) {
  requests.push(path);
  if (path.endsWith('__complete__')) return { text: async () => options.incomplete ? 'wrong' : 'test-version' };
  if (path === '/api/payloads') {
    const data = options.payloads || { dir: '/data/ps5_autoloader_linux', current: null,
      payloads: [{ name: 'linux.elf', size: 2097152 }, { name: 'other.elf', size: 4096 }] };
    return { ok: !options.scanFails, json: async () => data };
  }
  if (path.startsWith('/select')) {
    return { ok: !options.selectFails, text: async () => 'Not an ELF file' };
  }
  if (path === '/install') return { ok: !options.requestFails && !options.installFails };
  return { ok: !options.requestFails };
}

module.exports = { pickerDocument, routeFetch };
