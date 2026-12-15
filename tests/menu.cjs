// Run the actual page scripts with a minimal DOM and a fake Magelight bridge.
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const root = "magelight/EnhancedCharacterMenu/views/screen/";
class Element {
  constructor() {
    this.children = [];
    this.events = {};
    this.queries = {};
    this.classList = { add() {}, remove() {}, toggle() {}, contains() { return false; } };
    this.style = { setProperty() {} };
    this.offsetWidth = 160;
    this.offsetHeight = 80;
  }
  set textContent(value) { this.children = []; this.text = value; }
  append(...items) { this.children.push(...items); }
  appendChild(item) { this.append(item); }
  insertBefore(item) { this.children.unshift(item); }
  insertAdjacentHTML() {}
  querySelector(sel) { return this.queries[sel] ??= new Element(); }
  querySelectorAll() { return []; }
  addEventListener(k, cb) { this.events[k] = cb; }
}
const document = Object.assign(new Element(), {body: new Element(), documentElement:new Element(), createElement:()=>new Element(), createTextNode: text => text});
const sent = [], handlers = {};
const window = Object.assign(new Element(), { innerWidth: 1920, innerHeight: 1080, magelight: {
  send(channel, text) { assert.equal(channel,"ecm_send"); sent.push(text); },
  on(channel, cb) { handlers[channel] = cb; }
}});
let state;
window.ECM_DEMO = { onState: text => state = JSON.parse(text) };
const errors = [];
const env = vm.createContext({document, window, location: { hash: "" }, console: {error: (...args) => errors.push(args)}, requestAnimationFrame() {}, setTimeout() {}, clearTimeout() {}});
for (const file of ["demo.js", "app.js"]) vm.runInContext(fs.readFileSync(root + file, "utf8"), env);
assert.equal(state.boxes.length, 12);
assert.deepEqual(state.boxes.slice(3,6).map(b => b.label), ["Ammo", "Potions", "Food"]);
const update = () => handlers.ecm_state(JSON.stringify(state));
state.session = 42;
update();
update();
assert.deepEqual(sent, ["ready", "rendered 42"]);
const boxes = document.querySelector("#boxes").children;
assert.equal(boxes.length, 24);
const grid = document.querySelector("#grid").querySelector(".grid-cells");
for (let i=3; i<=5; ++i) {
  boxes[i*2+1].events.mouseenter();
  assert.equal(grid.children.length, 1);
  grid.children[0].events.mouseenter();
  const before = sent.length;
  window.events.keydown({key:"e", repeat:true});
  assert.equal(sent.length, before);
  window.events.keydown({key:"e"});
  assert.equal(sent.at(-1), "equip " + i + " " + (100+i) + " 0");
}
// Same name, same base form, different copy. Reordering must not redirect a command.
const items = state.boxes[1].items;
const a = {...items[0], equipped:false, listIndex:301};
const b = {...a, listIndex:302};
state.boxes[1].items = [a,b];
update();
boxes[3].events.mouseenter();
grid.children[1].events.mouseenter();
state.boxes[1].items = [b,a];
update();
window.events.keydown({key:"f"});
assert.equal(sent.at(-1), "favorite 1 " + b.formID + " 302");
state.boxes[1].items = [a];
update();
const count = sent.length;
window.events.keydown({key:"e"});
assert.equal(sent.length, count);
state.session++;
update();
assert.equal(sent.at(-1), "rendered 43");
assert.equal(errors.length, 0);
handlers.ecm_state(JSON.stringify({session:43, boxes:null}));
assert.equal(sent.at(-1), "failed 43");
assert.equal(errors.length, 1);
console.log("PASS: render handshake, 12 slots, actions, repeat keys, duplicate and missing copies, reopen");
