"use strict";

// Match Layout.h and Screens.h in landscape pixels. This is a local simulation.
const Preview = (() => {
  const hex = (typeof module === "undefined" ? Studio : require("./studio")).hex;
  const rows = [[101, 33, 135, 30], [101, 67, 135, 30], [101, 101, 135, 30]];
  const grid = [[4, 35, 113, 46], [123, 35, 113, 46], [4, 85, 113, 46], [123, 85, 113, 46]];
  const pair = [[170, 35, 66, 46], [170, 85, 66, 46]];
  const three = [[170, 35, 66, 30], [170, 68, 66, 30], [170, 101, 66, 30]];
  const hid = [[4, 65, 113, 31], [123, 65, 113, 31]];
  const walkie = Array.from({ length: 8 }, (_, i) => [4 + 59 * (i % 4), i < 4 ? 75 : 105, 55, 27]);
  const music = Array.from({ length: 8 }, (_, i) => [4 + 59 * (i % 4), i < 4 ? 34 : 67, 55, 29]);
  const pitches = ["Rest", "C5", "D5", "E5", "F5", "G5", "A5", "B5", "C6"];

  // Default registration order. Only the original eight tools have WFY1 icons.
  const tools = [
    { name: "Remote", buttons: [...grid, [52, 0, 128, 32]], labels: ["Power", "Mute", "Vol -", "Vol +", "TV > AC"] },
    { name: "Level", buttons: pair, labels: ["Zero", "Reset"] },
    { name: "Battery", buttons: [], labels: [] },
    { name: "Wolfy", buttons: rows, labels: ["Pet", "Howl", "Sound"] },
    { name: "Ports", buttons: grid, labels: ["Qwiic", "Grove", "HAT D2/D3", "USB stream"] },
    { name: "Nearby", buttons: [three[0], three[2], three[1]], labels: ["Wi-Fi", "BLE", "Beacon"] },
    { name: "Radios", buttons: [three[0], three[2], three[1], [4, 35, 162, 96]],
      labels: ["LoRa", "802.15.4", "Limit", "LoRa history"] },
    { name: "Themes", buttons: three, labels: ["USB", "Wi-Fi", "Reset"] },
    { name: "System", buttons: [], labels: [] },
    { name: "Focus", buttons: [...three, [4, 101, 79, 30], [87, 101, 79, 30]],
      labels: ["Start", "Reset", "Mode", "-1 min", "+1 min"] },
    { name: "Motion", buttons: pair, labels: ["Start", "Clear"] },
    { name: "Games", buttons: three, labels: ["Start", "Net", "Echo"] },
    { name: "Scope", buttons: three, labels: ["Start", "D2", "Full"] },
    { name: "Sensors", buttons: three, labels: ["Read", "Stop", "Addr"] },
    { name: "Air Mouse", buttons: [...hid, [4, 100, 232, 31]], labels: ["Pair", "Enable", "Right"] },
    { name: "Media", buttons: [...hid, [4, 100, 113, 31], [123, 100, 113, 31]],
      labels: ["Pair", "Enable", "Vol -", "Vol +"] },
    { name: "Walkie", buttons: walkie, labels: ["Demo", "Swap", "Phrase", "Send", "Prev", "Next", "Add A", "Del"] },
    { name: "Library", buttons: [[4, 56, 232, 23], [4, 81, 232, 23], [4, 106, 113, 26], [123, 106, 113, 26]],
      labels: ["A", "B", "USB", "Confirm"] },
    { name: "Update", buttons: [[4, 91, 112, 40], [124, 91, 112, 40]], labels: ["Start USB", "Install"] },
    { name: "Music", buttons: [...music, [4, 100, 57, 31], [65, 100, 42, 31], [194, 100, 42, 31]],
      labels: ["Play", "-10", "+10"] },
    { name: "FSK", buttons: [[4, 70, 75, 29], [83, 70, 74, 29], [161, 70, 75, 29],
      [4, 102, 75, 29], [83, 102, 74, 29], [161, 102, 75, 29]],
      labels: ["Listen", "A > B", "Pair 1", "Byte +", "Ant?", "Send"] },
    { name: "Home", buttons: [[4, 94, 76, 37], [84, 94, 74, 37], [162, 94, 74, 37]],
      labels: ["Read", "On", "Off"] },
    { name: "LoRaWAN", buttons: three, labels: ["Ant OK", "Join", "Send"] },
    { name: "LoRa Chat", buttons: walkie, labels: ["Demo", "Listen", "Phrase", "Send", "Prev", "Next", "Add A", "Del"] },
    { name: "Mesh", buttons: Array.from({ length: 4 }, (_, i) => [4 + 59 * i, 97, 55, 34]),
      labels: ["Ant OK", "Demo", "Phrase", "Send"] },
    { name: "Radio Settings", buttons: [[4, 66, 75, 30], [83, 66, 74, 30], [161, 66, 75, 30],
      [4, 100, 113, 31], [123, 100, 113, 31]], labels: ["Region Off", "LoRa SF7", "FSK 50 k", "Confirm ant", "Enable TX"] },
    { name: "Radio Pair", buttons: [[4, 94, 76, 37], [84, 94, 74, 37], [162, 94, 74, 37]],
      labels: ["USB", "Remove", "Confirm"] },
    { name: "Meshtastic", buttons: walkie, labels: ["Listen", "More", "Phrase", "Send", "Prev", "Next", "Add A", "Del"] }
  ];
  const desktopRects = [[4, 101, 92, 32], [100, 101, 136, 32], [104, 16, 80, 80], [184, 0, 56, 32]];
  const listRows = [[4, 33, 224, 32], [4, 67, 224, 32], [4, 101, 224, 32]];
  const demoNames = ["Walkie", "LoRa Chat", "Mesh"];
  const desktop = ["Menu", "Favorites", "Wolfy", "Battery"];
  const groups = {
    Messages: ["Meshtastic", "LoRa Chat", "Mesh"],
    Radio: ["Radios", "Nearby", "FSK", "LoRaWAN"],
    Control: ["Remote", "Home", "Media", "Air Mouse"],
    Tools: ["Level", "Ports", "Sensors", "Scope", "Motion", "Focus"],
    Play: ["Music", "Games"],
    Settings: ["Device setup", "Battery", "Wolfy", "Themes", "System", "Library", "Update",
      "Radio Settings", "Radio Pair", "Developer"]
  };
  const setup = Array.from({ length: 6 }, (_, i) => [4 + 119 * (i % 2), 33 + 34 * Math.floor(i / 2), 113, 30]);
  const favorites = [...grid, [110, 0, 70, 32]];
  const title = id => tools[id].name === "Walkie" ? "Messages" : tools[id].name;
  const time = utc => utc < 0 ? "--:--" :
    [Math.floor(utc / 60), utc % 60].map(n => String(n).padStart(2, "0")).join(":");
  const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789.?!";
  const phrases = ["Ready", "On my way", "Wait here", "Meet at base", "OK"];
  const pulseMs = 250, traceWidth = 50;
  const readings = [
    -109, -111, -108, -110, -79, -68, -81, -95, -101, -106, -109, -107,
    -102, -55, -66, -86, -97, -99, -104, -106, -91, -99, -108, -110,
    -106, -108, -60, -43, -50, -67, -84, -92, -98, -104, -109, -108
  ];

  function record(stats, dbm) {
    stats.min = Math.min(stats.min ?? dbm, dbm);
    stats.max = Math.max(stats.max ?? dbm, dbm);
    stats.sum += dbm;
    stats.count++;
    stats.mean = -Math.round(-stats.sum / stats.count);
  }

  // Track the full path. Crossing another target, reversing or dragging far
  // enough to swipe cancels the tap, even if the pointer ends where it began.
  class Touch {
    constructor(device, { x, y }) {
      this.device = device;
      this.origin = device.state;
      this.target = device.hit(x, y);
      this.x = this.maxX = x;
      this.y = this.minY = this.maxY = y;
      this.horizontal = device.name !== "Desktop" && x < 16;
      this.vertical = y < 32 || device.list;
    }
    move({ x, y }) {
      if (Math.abs(x - this.x) > 24 || (this.maxY > this.y + 12 && y < this.maxY - 12) ||
          (this.minY < this.y - 12 && y > this.minY + 12)) this.vertical = false;
      if (Math.abs(y - this.y) > 24 || x < this.maxX - 12) this.horizontal = false;
      this.minY = Math.min(this.minY, y);
      this.maxY = Math.max(this.maxY, y);
      this.maxX = Math.max(this.maxX, x);
      if (this.device.hit(x, y) !== this.target || Math.abs(x - this.x) > 24 || Math.abs(y - this.y) > 24)
        this.target = undefined;
    }
    release(point) {
      this.move(point);
      if (this.horizontal && this.maxX - this.x >= 60) return "back";
      if (this.vertical && this.y < 32 && this.maxY - this.y >= 45) return "favorites";
      if (this.vertical && this.y >= 32) {
        if (this.y - this.minY >= 32) return "down";
        if (this.maxY - this.y >= 32) return "up";
      }
      return this.target;
    }
  }

  // The keys and display share one gesture. After a chord or long press,
  // keep every input down until its own release, without accepting a new tap.
  function bindControls(device, press, { next, select, back, screen, point, events, workspace }) {
    const down = new Set();
    let owner, delay;
    function cancel() {
      clearTimeout(delay);
      owner = null;
    }
    function start(source, action, hold, touch) {
      const neutral = down.size === 0;
      down.add(source);
      if (!neutral) return cancel();
      const origin = device.state;
      owner = { source, action, origin, touch };
      if (hold) delay = setTimeout(() => {
        cancel();
        press(hold, origin);
      }, 700);
    }
    function finish(source, event, aborted = false) {
      down.delete(source);
      if (owner?.source !== source) return;
      const { action, touch, origin } = owner;
      cancel();
      if (aborted) return;
      const target = touch ? touch.release(point(event)) : action;
      if (target !== undefined) press(target, origin);
    }
    function bindPointer(element, action, hold) {
      element.onpointerdown = event => {
        if (event.button || workspace.disabled) return;
        element.setPointerCapture(event.pointerId);
        start(event.pointerId, action, hold, element === screen ? new Touch(device, point(event)) : null);
      };
      element.onpointermove = event => {
        if (owner?.source !== event.pointerId) return;
        if (owner.touch) owner.touch.move(point(event));
        else {
          const bounds = element.getBoundingClientRect();
          if (event.clientX < bounds.left || event.clientX >= bounds.right ||
              event.clientY < bounds.top || event.clientY >= bounds.bottom) cancel();
        }
      };
      element.onpointerup = event => finish(event.pointerId, event);
      element.onlostpointercapture = element.onpointercancel = event => finish(event.pointerId, event, true);
    }
    bindPointer(screen);
    for (const [button, action, hold] of [[next, "next", "favorites"], [select, "select", "desktop"], [back, "back"]]) {
      bindPointer(button, action, hold);
      button.oncontextmenu = event => event.preventDefault();
      button.onkeydown = event => {
        if (event.key !== " " && event.key !== "Enter") return;
        event.preventDefault();
        if (!event.repeat) start(event.code || event.key, action, hold);
      };
      button.onblur = () => {
        if (owner?.action === action && typeof owner.source === "string") cancel();
      };
      // Assistive clicks have no preceding pointer or keyboard events.
      button.onclick = event => {
        if (event.detail !== 0) return;
        if (down.size) cancel();
        else press(action);
      };
    }
    // A second contact can move focus before the physical key comes up.
    events.addEventListener("keyup", event => {
      const source = event.code || event.key;
      if (!down.has(source)) return;
      event.preventDefault();
      finish(source, event);
    });
    events.addEventListener("blur", () => {
      down.clear();
      cancel();
    });
    return { get active() { return down.size > 0; } };
  }

  class Device {
    name = "Desktop";
    parents = [];
    groups = structuredClone(groups);
    focus = 0;
    active = -1;
    lastTool = 0;
    favorites = [2, 6, 7, 8];
    order = tools.map((_, i) => i);
    volume = 3;
    dim = false;
    saver = false;
    utc = -1;
    sound = false;
    threshold = -80;
    history = [];
    melody = Array(8).fill(0);
    bpm = 120;
    state = {};
    radio = { france: false, sf: 7, slow: false, antenna: false, tx: false };

    get tool() { return tools.findIndex(tool => tool.name === this.name); }
    get open() { return this.tool >= 0; }
    get list() { return this.name === "Menu" || this.name === "Developer" || Object.hasOwn(groups, this.name); }
    get demo() { return this.parents.at(-1)?.name === "Developer"; }
    get labels() {
      if (this.name === "Menu") return Object.keys(groups);
      if (this.name === "Developer") return demoNames.map(name => name + " demo");
      if (this.list) return this.groups[this.name];
      if (demoNames.includes(this.name) && this.active < 0)
        return [this.demo ? "Start demo" : this.name === "Mesh" ? "Ant OK" : "Listen"];
      switch (this.name) {
        case "Desktop": return desktop;
        case "Favorites": return [...this.favorites.map(title), "Setup"];
        case "Setup": return [this.sound ? ["", "Vol low", "Vol mid", "Vol high"][this.volume] : "Muted",
          this.dim ? "Dim colors" : "Full colors", this.saver ? "Saver 15s" : "Normal 30s",
          "Set UTC", "Arrange", "Deep sleep"];
        case "Arrange": {
          const { favorite } = this.state;
          const fixed = !this.neighbor(-1) && !this.neighbor(1);
          return ["< Tool", "Tool >", fixed ? "Fixed" : "Earlier", fixed ? "Fixed" : "Later",
            (favorite + 1) + ": " + title(this.favorites[favorite]), "Pin here"];
        }
        case "Clock": return ["Hour +", "Minute +", "Cancel", "Set"];
        case "Sleep": return ["Cancel", "Sleep 60s"];
      }
      const labels = tools[this.tool].labels.slice();
      const s = this.state, running = this.active >= 0;
      switch (this.name) {
        case "Radio Settings": return [this.radio.france ? "France" : "Region Off", "LoRa SF" + this.radio.sf,
          this.radio.slow ? "FSK 25 k" : "FSK 50 k", this.radio.antenna ? "Antenna OK" : "Confirm ant",
          this.radio.tx ? "TX enabled" : "Enable TX"];
        case "Remote": if (s.climate) return ["Off", "Fan only", "Cool 22 C", "Cool 24 C", "AC > TV"]; break;
        case "Wolfy": labels[2] += this.sound ? " on" : " off"; break;
        case "Mesh": if (running) labels[0] = "Stop"; break;
        case "Radio Pair": if (running) labels[0] = "Cancel"; break;
        case "LoRaWAN": if (running) labels[0] = "Cancel"; break;
        case "Home": if (running) labels[0] = "Cancel"; break;
        case "Radios":
          if (running) labels[this.active] = "Stop";
          labels[2] = s.energy ? "Channel " + s.energy.channel : "Limit " + this.threshold;
          if (s.pulse) labels[3] = s.showPeaks ? "Statistics" : "Peaks";
          break;
        case "Nearby":
          if (running) labels[this.active] = "Stop";
          break;
        case "Themes":
          if (running && this.active < 2) labels[this.active] = "Stop";
          break;
        case "Focus":
          labels[0] = running ? "Pause" : s.paused ? "Resume" : "Start";
          if (running) labels[2] = "-";
          if (s.mode !== 1 || running || s.paused || s.minutes === 1) labels[3] = "-";
          if (s.mode !== 1 || running || s.paused || s.minutes === 99) labels[4] = "-";
          break;
        case "Motion": case "Scope":
          if (running) labels[0] = "Stop";
          if (s.d3) labels[1] = "D3";
          if (s.auto) labels[2] = "Auto";
          break;
        case "Games": if (running) return ["Stop", "Left", "Right"]; break;
        case "Air Mouse": case "Media":
          if (running) labels[0] = "Stop";
          if (s.enabled) labels[1] = this.name === "Media" ? "Play/Pause" : "Left";
          break;
        case "Meshtastic":
          if (running) labels[0] = "Stop";
          labels[6] = alphabet[s.letter] === " " ? "Space" : "Add " + alphabet[s.letter || 0];
          break;
        case "LoRa Chat": case "Walkie":
          if (running) labels[0] = "Stop";
          if (running && this.name === "LoRa Chat") labels[1] = "Swap";
          labels[6] = alphabet[s.letter] === " " ? "Space" : "Add " + alphabet[s.letter || 0];
          break;
        case "Library": if (running) labels[2] = "Cancel"; break;
        case "Update": if (running) labels[0] = "Cancel"; break;
        case "FSK":
          if (running) labels[0] = "Stop";
          if (s.sideB) labels[1] = "B > A";
          labels[2] = "Pair " + (s.pair || 1);
          break;
        case "Music":
          if (running) labels[0] = "Stop";
          return [...this.melody.map(n => pitches[n]), ...labels];
      }
      return labels;
    }

    get first() {
      return this.list ? Math.max(0, Math.min(this.focus - 1, this.labels.length - listRows.length)) : 0;
    }
    get rects() {
      if (this.list) return listRows.slice(0, this.labels.length - this.first);
      switch (this.name) {
        case "Desktop": return desktopRects;
        case "Favorites": return favorites;
        case "Setup": case "Arrange": return setup;
        case "Clock": return grid;
        case "Sleep": return grid.slice(2);
        case "Walkie": case "Mesh": case "LoRa Chat": if (this.active < 0) return [[4, 85, 232, 46]];
      }
      return tools[this.tool].buttons;
    }
    get heading() {
      const s = this.state;
      if (this.name === "Clock") return s.saved ? "UTC set" : "UTC " + time(s.utc);
      if (this.name === "Arrange") return (s.slot + 1) + ". " + title(this.order[s.slot]);
      if (this.name === "Sleep") return "Deep sleep";
      return this.name;
    }
    get description() {
      return [this.heading, this.labels[this.focus]].filter(Boolean).join(" · ");
    }
    hit(x, y) {
      function inside([a, b, w, h]) { return x >= a && x < a + w && y >= b && y < b + h; }
      if (this.name !== "Desktop" && inside([0, 0, 48, 32])) return "back";
      const i = this.rects.findIndex(inside);
      if (i !== -1) return this.first + i;
    }
    show(name, focus = 0) {
      this.archivePulse();
      this.name = name;
      this.focus = focus;
      this.active = -1;
      this.state = {};
    }
    enter(name) {
      this.parents.push({ name: this.name, focus: this.focus });
      if (name === "Device setup") name = "Setup";
      if (this.name === "Developer") name = demoNames[this.focus];
      this.show(name, name === "Remote" ? 3 : 0);
      if (this.open) this.lastTool = this.tool;
      if (name === "Clock") this.state.utc = Math.max(0, this.utc);
      if (name === "Arrange") this.state = { slot: this.order.indexOf(this.lastTool), favorite: 0 };
    }
    press(key, origin = this.state) {
      // A held control must not act on a different screen or restart a finished session.
      if (origin !== this.state) return;
      if (key === "desktop" || key === "favorites") {
        this.parents = [];
        this.show("Desktop");
        if (key === "favorites") this.enter("Favorites");
        return;
      }
      if (key === "back") {
        const parent = this.parents.pop();
        if (parent) this.show(parent.name, parent.focus);
        return;
      }
      const labels = this.labels;
      if (key === "next") {
        if (labels.length) this.focus = (this.focus + 1) % labels.length;
        return;
      }
      if (this.list && (key === "up" || key === "down")) {
        this.focus = Math.max(0, Math.min(labels.length - 1, this.focus + (key === "up" ? -1 : 1)));
        return;
      }
      const i = key === "select" ? this.focus : key;
      if (!Number.isInteger(i) || i < 0 || i >= labels.length) return;
      this.focus = i;
      if (this.open) return this.activate(i);
      if (this.list || this.name === "Desktop" || this.name === "Favorites") this.enter(labels[i]);
      else this.configure(i);
    }

    // Arrange swaps the neighboring tools in a group and their saved slots.
    neighbor(step) {
      const id = this.order[this.state.slot];
      if (id < 4 || tools[id].name === "Walkie") return;
      const group = Object.values(this.groups).find(list => list.includes(tools[id].name));
      const from = group.indexOf(tools[id].name), to = from + step;
      const other = tools.findIndex(tool => tool.name === group[to]);
      if (other >= 4) return { group, from, to, next: this.order.indexOf(other) };
    }
    configure(i) {
      const s = this.state;
      if (this.name === "Setup") {
        if (i === 0) {
          if (!this.sound) { this.sound = true; this.volume = 1; }
          else if (this.volume < 3) this.volume++;
          else this.sound = false;
        } else if (i === 1) this.dim = !this.dim;
        else if (i === 2) this.saver = !this.saver;
        else this.enter(["Clock", "Arrange", "Sleep"][i - 3]);
      } else if (this.name === "Arrange") {
        const slot = s.slot, id = this.order[slot];
        if (i < 2) s.slot = (slot + (i ? 1 : -1) + tools.length) % tools.length;
        else if (i < 4) {
          const swap = this.neighbor(i === 2 ? -1 : 1);
          if (swap) {
            const { group, from, to, next } = swap;
            [group[from], group[to]] = [group[to], group[from]];
            this.order[slot] = this.order[next];
            this.order[next] = id;
            s.slot = next;
          }
        } else if (i === 4) s.favorite = (s.favorite + 1) % 4;
        else {
          const previous = this.favorites.indexOf(id);
          if (previous >= 0) this.favorites[previous] = this.favorites[s.favorite];
          this.favorites[s.favorite] = id;
        }
      } else if (this.name === "Clock") {
        s.saved = i === 3;
        if (i === 0) s.utc = (s.utc + 60) % 1440;
        else if (i === 1) s.utc = s.utc - s.utc % 60 + (s.utc + 1) % 60;
        else if (i === 2) this.press("back");
        else this.utc = s.utc;
      } else if (this.name === "Sleep") this.press(i ? "desktop" : "back");
    }

    archivePulse() {
      const p = this.state.pulse;
      if (!p) return;
      this.history.unshift({ count: p.count, min: p.min, mean: p.mean, max: p.max });
      if (this.history.length > 5) this.history.pop();
    }

    get tickMs() {
      if (["Mesh", "Meshtastic"].includes(this.name) && this.active >= 0) return 1000;
      if (this.name === "Home" && (this.active >= 0 || this.state.lamp)) return 500;
      if (this.state.share || this.state.chatRemaining) return 1000;
      if (this.state.pulse || this.state.energy) return pulseMs;
      if (this.state.beat !== undefined) return 60000 / this.bpm;
      return 0;
    }

    // One local sample or beat per tick. Redrawing never advances time.
    tick() {
      if (this.name === "Mesh") {
        if (this.active >= 0 && ++this.state.seconds >= 60) {
          this.active = -1;
          this.focus = 0;
          this.state = { timedOut: true };
        }
        return;
      }
      if (this.name === "Meshtastic" && this.active >= 0) {
        if (++this.state.seconds === 4) {
          this.state.inbox = "Bonjour from another LongFast node. Meet by the main gate.";
          this.state.status = "Demo received";
        } else if (this.state.seconds >= 60) {
          this.active = -1;
          this.state = { status: "Timed out" };
        }
        return;
      }
      if (this.name === "Home") {
        if (this.active >= 0) {
          this.state = { lamp: this.active === 1 ? "ON" : this.active === 2 ? "OFF" : this.state.last || "OFF",
            age: 0 };
          this.active = -1;
        } else if (this.state.lamp && ++this.state.age === 20) this.state = {};
        return;
      }
      if (this.state.chatRemaining) {
        if (--this.state.chatRemaining === 0) {
          this.active = -1;
          this.focus = 0;
          this.state = { chatStatus: "Timed out" };
        }
        return;
      }
      if (this.state.share) {
        if (--this.state.share === 0) {
          this.active = -1;
          this.state = { timedOut: true };
        }
        return;
      }
      if (this.state.beat !== undefined) {
        if (++this.state.beat === this.melody.length) {
          this.active = -1;
          this.state = {};
        }
        return;
      }
      const { pulse: p, energy } = this.state;
      const session = p || energy;
      if (!session) return;
      if (session.count * pulseMs >= 60000) {
        this.archivePulse();
        this.active = -1;
        this.state = { timedOut: true };
        return;
      }
      if (energy) {
        const { channel, channels } = energy;
        energy.dbm = -105 + (17 * channel + 3 * energy.count++) % 62;
        record(channels[channel] ??= { sum: 0, count: 0 }, energy.dbm);
        return;
      }
      const dbm = readings[p.count % readings.length];
      record(p, dbm);
      let peak = false;
      if (p.trace.length >= 4) {
        const mean = p.trace.slice(-4).reduce((sum, sample) => sum + sample.dbm, 0) / 4;
        if (p.armed && dbm >= mean + 10) {
          p.armed = false;
          p.peaks.unshift(dbm);
          if (p.peaks.length > 3) p.peaks.pop();
          peak = true;
        } else if (!p.armed && dbm > p.peaks[0]) {
          p.peaks[0] = dbm;
          peak = true;
        }
        if (dbm <= mean + 5) p.armed = true;
      }
      p.alert = peak ? 500 / pulseMs : Math.max(0, p.alert - 1);
      p.trace.push({ dbm, peak });
      if (p.trace.length > traceWidth) p.trace.shift();
    }

    // Show deterministic example states. No clocks, sensors, storage or transport.
    activate(i) {
      const s = this.state, running = this.active >= 0;
      switch (this.name) {
        case "Radio Settings": {
          const radio = this.radio;
          if (i === 0) radio.france = !radio.france;
          else if (i === 1) radio.sf = radio.sf === 9 ? 7 : radio.sf + 1;
          else if (i === 2) radio.slow = !radio.slow;
          else if (i === 3) radio.antenna = radio.france && !radio.antenna;
          else if (i === 4) radio.tx = radio.antenna && !radio.tx;
          if (i < 3) radio.antenna = false;
          if (i < 4) radio.tx = false;
          break;
        }
        case "Radio Pair":
          if (i === 0 || (i === 1 && !running)) {
            this.active = running ? -1 : i;
            this.state = { status: running ? "Cancelled" : i === 0 ? "Demo: pair Chat board A?" : "Remove Chat and Mesh?" };
          } else if (i === 2 && running) {
            this.state = { status: this.active === 0 ? "Simulated pairing" : "Simulated removal" };
            this.active = -1;
          }
          break;
        case "Mesh":
          if (i === 0) {
            this.active = -1;
            if (this.demo && !running) {
              this.active = 0;
              this.state = { seconds: 0, phrase: 0 };
            } else this.state = { status: running ? "Stopped" : "Mesh locked" };
          } else if (running && i === 2) s.phrase = (s.phrase + 1) % phrases.length;
          else if (running && i === 3) s.inbox = phrases[s.phrase];
          break;
        case "Meshtastic":
          if (i === 0) {
            this.active = running ? -1 : 0;
            this.state = running ? { status: "Stopped" } :
              { seconds: 0, phrase: 0, letter: 0, draft: "", offset: 0, status: "Demo listening" };
          } else if (running) {
            if (i === 1) s.offset = s.offset + 32 < (s.inbox?.length || 0) ? s.offset + 32 : 0;
            else if (i === 2) {
              s.draft = phrases[s.phrase];
              s.phrase = (s.phrase + 1) % phrases.length;
            } else if (i === 3) s.status = s.draft.trim() ? "Demo sent" : "Check text";
            else if (i === 4 || i === 5) {
              s.letter = (s.letter + (i === 4 ? -1 : 1) + alphabet.length) % alphabet.length;
            } else if (i === 6) {
              if (s.draft.length < 32) s.draft += alphabet[s.letter];
              else s.status = "Draft full";
            } else if (i === 7) s.draft = s.draft.slice(0, -1);
          }
          break;
        case "Remote": if (i === 4) s.climate = !s.climate; break;
        case "Home":
          if (running && i === 0) {
            this.active = -1;
            this.state = {};
          } else if (!running && (i === 0 || s.lamp)) {
            this.active = i;
            this.state = { last: s.lamp };
          }
          break;
        case "Wolfy":
          if (i === 2) this.sound = !this.sound;
          else return i === 0 ? "Happy" : "Howl";
          break;
        case "LoRaWAN":
          if (i === 0) {
            this.active = running ? -1 : 0;
            this.state = {};
          } else if (i === 1 && this.active === 0) this.active = 1;
          else if (i === 2 && this.active === 1) {
            this.active = -1;
            this.state = { sent: true };
          }
          break;
        case "FSK":
          if (i === 0) {
            this.active = running ? -1 : 0;
            s.byte = 0;
          } else if (!running && i === 1) s.sideB = !s.sideB;
          else if (!running && i === 2) s.pair = (s.pair || 1) % 16 + 1;
          else if (running && i === 3) s.byte = (s.byte + 1) % 256;
          break;
        case "Music":
          if (i === 8 && this.melody.some(Boolean)) {
            this.active = running ? -1 : i;
            this.state = running ? {} : { beat: 0 };
          } else if (!running) {
            if (i < 8) this.melody[i] = (this.melody[i] + 1) % pitches.length;
            if (i === 9 && this.bpm > 60) this.bpm -= 10;
            if (i === 10 && this.bpm < 180) this.bpm += 10;
          }
          break;
        case "Nearby":
          this.active = i === this.active ? -1 : i;
          this.state = this.active >= 0 ? { share: 120 } : {};
          break;
        case "Radios":
          if (i === 2) {
            if (s.energy) {
              s.energy.channel = s.energy.channel === 26 ? 11 : s.energy.channel + 1;
              s.energy.dbm = undefined;
            } else this.threshold = this.threshold === -40 ? -120 : this.threshold + 5;
          } else if (i === 3) {
            if (s.pulse) s.showPeaks = !s.showPeaks;
            else s.historyPage = ((s.historyPage || 0) + 1) % (this.history.length + 1);
          } else {
            this.archivePulse();
            this.active = i === this.active ? -1 : i;
            this.state = {};
            if (this.active === 0) {
              this.state.pulse = { count: 0, sum: 0, armed: true, alert: 0, peaks: [], trace: [] };
            } else if (this.active === 1) {
              this.state.energy = { count: 0, channel: 15, channels: {} };
            }
            this.tick();
          }
          break;
        case "Focus":
          if (this.labels[i] === "-") break;
          if (i === 0) {
            s.paused = running;
            this.active = running ? -1 : 0;
          } else if (i <= 2) {
            this.active = -1;
            s.paused = false;
            if (i === 2) s.mode = ((s.mode || 0) + 1) % 3;
          } else s.minutes = (s.minutes || 5) + (i === 3 ? -1 : 1);
          break;
        case "Motion":
          this.active = i === 0 && !running ? 0 : -1;
          s.steps = i === 0 ? 42 : 0;
          break;
        case "Games":
          if (i === 0) {
            this.active = running ? -1 : 0;
            s.lane = 1;
          } else if (running) s.lane = i === 1 ? 0 : 2;
          else s.echo = i === 2;
          break;
        case "Scope":
          if (i === 0) {
            this.active = running ? -1 : 0;
            s.trace = true;
          } else if (i === 1) s.d3 = !s.d3;
          else s.auto = !s.auto;
          break;
        case "Sensors":
          this.active = i === 0 ? 0 : -1;
          if (i === 2) s.address = ((s.address || 0) + 1) % 3;
          break;
        case "Air Mouse": case "Media":
          if (i === 0) {
            this.active = running ? -1 : 0;
            this.state = {};
          } else if (s.enabled) s.action = this.labels[i];
          else if (i === 1 && running) s.enabled = true;
          break;
        case "LoRa Chat": case "Walkie": {
          const chat = this.name === "LoRa Chat";
          if (chat && !this.demo) {
            this.state = { chatStatus: "Pair unavailable" };
            break;
          }
          if (i === 0) {
            this.active = running ? -1 : 0;
            this.state = running ? { chatStatus: "Stopped" } :
              { side: 0, inbox: [], draft: phrases[0], letter: 0, phrase: 0, chatRemaining: 60 };
          } else if (running) {
            if (!chat) s.sent = false;
            if (i === 1) {
              s.side = 1 - s.side;
              s.letter = s.phrase = 0;
              s.draft = phrases[0];
              if (chat) s.chatStatus = "Local only";
            } else if (i === 2) {
              s.phrase = (s.phrase + 1) % phrases.length;
              s.draft = phrases[s.phrase];
            } else if (i === 3) {
              if (s.draft.trim()) {
                s.inbox[1 - s.side] = s.draft;
                if (!chat) s.sent = true;
              }
              if (chat) s.chatStatus = s.draft.trim() ? "Sent locally" : "Check text";
            } else if (i === 4 || i === 5) {
              s.letter = (s.letter + (i === 4 ? -1 : 1) + alphabet.length) % alphabet.length;
            } else if (i === 6 && s.draft.length < (chat ? 28 : 20)) s.draft += alphabet[s.letter];
            else if (i === 6 && chat) s.chatStatus = "Full";
            else if (i === 7) s.draft = s.draft.slice(0, -1);
          }
          break;
        }
        case "Library":
          if (i < 2 && !running) s.slot = i;
          if (i === 2) this.active = running ? -1 : 2;
          if (i === 3 && running) this.active = -1;
          break;
        case "Update":
          if (i === 0) {
            this.active = running ? -1 : 0;
            s.done = false;
          } else if (running) {
            this.active = -1;
            s.done = true;
          }
          break;
        default: this.active = i === this.active ? -1 : i;
      }
    }
  }

  // Match DesktopView.h. The landscape follows the four animation steps,
  // independent of which custom sprite is assigned to each step.
  const glyphs = [
    [0x0fe, 0x101, 0x101, 0x155, 0x101, 0x101, 0x13e, 0x140, 0x180],
    [0x082, 0x101, 0x129, 0x155, 0x139, 0x111, 0x092, 0x010, 0x038],
    [0x000, 0x040, 0x1ff, 0x040, 0x000, 0x004, 0x1ff, 0x004, 0x000],
    [0x00c, 0x019, 0x019, 0x01f, 0x03e, 0x070, 0x0e0, 0x1c0, 0x080],
    [0x000, 0x0fe, 0x101, 0x145, 0x1e9, 0x141, 0x1bb, 0x0c6, 0x000],
    [0x038, 0x0ba, 0x1ff, 0x0c6, 0x0c6, 0x0c6, 0x1ff, 0x0ba, 0x038],
    [0x000, 0x17f, 0x000, 0x000, 0x17f, 0x000, 0x000, 0x17f, 0x000],
    [0x010, 0x038, 0x038, 0x1ff, 0x0fe, 0x07c, 0x07c, 0x06c, 0x082]
  ];
  function icon(rect, x, y, index, ink) {
    glyphs[index].forEach((bits, row) => {
      for (let col = 0; col < 9; col++)
        if (bits & (0x100 >> col)) rect(x + 2 * col, y + 2 * row, 2, 2, ink);
    });
  }

  function landscape(rect, palette, step) {
    const [bg, panel, selected, , , muted, line] = palette;
    const sun = palette[13], drift = [0, 2, 4, 2][step];
    for (const x of [26, 72, 131, 197, 217]) {
      const y = 30 + x % 17;
      rect(x, y, 2, 2, muted);
      if (x % 4 === step) {
        rect(x - 2, y, 6, 2, muted);
        rect(x, y - 2, 2, 6, muted);
      }
    }
    rect(72, 46, 16, 24, sun);
    rect(70, 48, 20, 20, sun);
    rect(68, 50, 24, 16, sun);
    rect(66, 54, 28, 8, sun);
    rect(56 + drift, 56, 22, 2, bg);
    rect(82 + drift, 60, 26, 2, bg);
    const ridge = [
      56, 54, 50, 46, 44, 48, 50, 54, 58, 60, 58, 54, 56, 60, 62,
      64, 64, 66, 66, 68, 68, 66, 64, 60, 58, 60, 60, 62, 58, 54,
      52, 48, 52, 54, 58, 56, 60, 64, 62, 58, 54, 52, 48, 50, 52,
      56, 54, 50, 48, 44, 40, 44, 48, 50, 52, 50, 46, 44, 42, 38
    ];
    ridge.forEach((y, i) => {
      rect(i * 4, y, 4, 72 - y, selected);
      if (y < 50 && i < 20) rect(i * 4, y, 4, 2, line);
    });
    rect(0, 72, 240, 24, panel);
    rect(22, 72, 92, 2, line);
    rect(67 + drift, 72, 26, 2, sun);
    rect(72 - drift, 76, 16, 2, sun);
    rect(74 + drift, 80, 12, 2, sun);
    rect(76 - drift, 84, 6, 2, sun);
    rect(26, 76, 34, 2, selected);
    rect(44 + drift, 82, 16, 2, line);
    rect(86 + drift, 78, 20, 2, selected);
    function pine(x, feet, size, ink) {
      [1, 1, 3, 5, 3, 5, 7, 5, 7, 9, 1, 1].forEach((width, i) =>
        rect(x - (width >> 1) * size, feet - (12 - i) * size, width * size, size, ink));
    }
    for (const x of [10, 22, 36, 44, 52, 108, 186, 194, 212, 224, 232])
      pine(x, 74, x % 3 === 0 ? 2 : 1, palette[9]);
    for (const x of [16, 30, 200, 220, 230]) pine(x, 88, x === 16 || x === 220 ? 4 : 2, bg);
    rect(0, 82, 34, 14, bg);
    rect(0, 86, 48, 10, bg);
    rect(0, 90, 62, 6, bg);
    rect(104, 84, 136, 12, bg);
    rect(94, 88, 18, 8, bg);
    rect(84, 92, 14, 4, bg);
    rect(104, 84, 76, 2, line);
    rect(94, 88, 14, 2, line);
  }

  function render(ctx, device, theme, frame, art, step = 0, pose = "Idle") {
    const { tool, open, focus, active, name, labels, state: s } = device;
    const running = active >= 0;
    const palette = theme.palette.map(hex);
    const [bg, panel, selected, accent, text, muted, line, success] = palette;
    const luma = theme.palette.map(([r, g, b]) => Math.floor((299 * r + 587 * g + 114 * b) / 1000));
    const good = luma.slice(0, 2).some(v => Math.abs(v - luma[7]) < 55) ? accent : success;
    function rect(x, y, w, h, color, radius = 0) {
      ctx.fillStyle = color;
      ctx.beginPath();
      ctx.roundRect(x, y, w, h, radius);
      ctx.fill();
    }
    function label(value, x, y, size = 1, color = text, max = 230) {
      ctx.fillStyle = color;
      ctx.font = "bold " + size * 9 + "px monospace";
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillText(value, x, y, max);
    }
    const high = s.pulse && s.pulse.trace.at(-1).dbm >= device.threshold;
    function stats(values, y) {
      ["Min", "Mean", "Max >"].forEach((name, i) => {
        const x = 35 + 50 * i;
        label(name, x, y + 5, 1, muted);
        label(String([values?.min, values?.mean, values?.max][i] ?? "--"), x, y + 16, 1.25);
      });
    }
    function wolf() {
      ctx.drawImage(art[frame], 10, 33);
      ctx.drawImage(art[19], 14, 113);
      label("Twist", 60, 121, 1, muted);
    }
    function miniWolf(pose) {
      // Match the board's 2:1 sampling. Thin custom art may miss an entire pass.
      const pixels = theme.frames[pose];
      for (const [dx, dy] of [[1, 1], [0, 1], [1, 0], [0, 0]]) {
        let visible = false;
        for (let y = dy; y < 80; y += 2) {
          for (let x = dx; x < 80; x += 2) {
            if (!pixels[(y * 80 + x) * 4 + 3]) continue;
            ctx.drawImage(art[pose], x, y, 1, 1, 119 + (x >> 1), 38 + (y >> 1), 1, 1);
            visible = true;
          }
        }
        if (visible) return;
      }
    }

    function tile([x, y, w, h], chosen) {
      if (chosen) {
        rect(x, y, w, h, accent, 8);
        rect(x + 2, y + 2, w - 4, h - 4, selected, 6);
      } else rect(x, y, w, h, panel, 8);
    }

    rect(0, 0, 240, 135, bg);
    if (name === "Desktop") {
      landscape(rect, palette, step);
      ctx.drawImage(art[frame], 104, 16);
      if (focus === 2) {
        for (const x of [101, 185]) {
          rect(x, 24, 2, 72, accent);
          rect(x < 104 ? x : x - 6, 96, 8, 2, accent);
        }
      }
      label(time(device.utc), 40, 16, 2);
      label("UTC", 86, 19, 1, muted);
      if (focus === 3) tile(desktopRects[3], true);
      if (pose === "Charging") {
        rect(172, 2, 2, 2, good);
        rect(170, 4, 3, 2, good);
        rect(168, 6, 4, 2, good);
        rect(166, 8, 9, 2, good);
        rect(170, 10, 4, 2, good);
        rect(169, 12, 3, 2, good);
        rect(168, 14, 2, 2, good);
      }
      desktopRects.slice(0, 2).forEach(([x, y, w, h], i) => {
        const ink = focus === i ? bg : text;
        rect(x, y, w, h, focus === i ? accent : panel, 7);
        icon(rect, x + 10, y + 7, 6 + i, ink);
        label(labels[i], x + w / 2 + 13, y + h / 2, i ? 1.5 : 2, ink);
      });
    }
    label("78%", 197, 16);
    rect(213, 10, 20, 12, text, 2);
    rect(214, 11, 18, 10, bg);
    rect(233, 14, 2, 4, text);
    rect(215, 12, 13, 8, good);
    if (name === "Desktop") return;
    label("< Back", 24, 16);
    if (device.list) {
      label(name, 116, 16, 2);
      const first = device.first, count = labels.length;
      device.rects.forEach(([x, y, w, h], row) => {
        const i = first + row, chosen = i === focus;
        const ink = chosen ? bg : text;
        rect(x, y, w, h, chosen ? accent : panel, 7);
        const route = name === "Developer" ? demoNames[i] : labels[i] === "Developer" ? "Walkie" : labels[i];
        const id = tools.findIndex(tool => tool.name === route);
        if (name === "Menu") icon(rect, x + 10, y + 7, i, chosen ? ink : accent);
        else if (id >= 0 && id < 8) {
          if (chosen) rect(x + 7, y + 4, 24, 24, panel, 4);
          ctx.drawImage(art[16 + id], x + 11, y + 8);
        } else if (id >= 8) {
          for (const dx of [12, 20]) for (const dy of [9, 17]) rect(x + dx, y + dy, 6, 6, chosen ? ink : accent);
        }
        const left = name === "Menu" || id >= 0 ? 38 : 10;
        const size = labels[i].length * 12 <= w - left - 24 ? 2 : 1.5;
        label(labels[i], x + left + labels[i].length * 3 * size, y + 16, size, ink);
        if (chosen) label(">", x + w - 13, y + 16, 2, ink);
      });
      if (count > listRows.length) {
        const height = Math.floor(96 * listRows.length / count);
        const offset = Math.floor(first * (96 - height) / (count - listRows.length));
        rect(233, 35, 3, 96, selected);
        rect(233, 35 + offset, 3, height, accent);
      }
      return;
    }
    if (!open) {
      if (name === "Favorites") label(device.heading, 79, 16, 1);
      else label(device.heading, 116, 16, device.heading.length <= 14 ? 1.5 : 1);
      if (name === "Sleep") {
        label("Auto restart in 60 s", 120, 45, 1.5);
        label("Keys and touch will be off", 120, 69, 1, muted);
      }
    } else {
      if (name === "Wolfy") {
        label("Wolfy   Lv 2  35 XP", 116, 8, 1, accent);
        label("Happy  3/9 badges", 116, 24, 1, muted);
      } else if (s.pulse) label("LoRa 868 MHz", 116, 16, 1.5);
      else if (s.energy) label("2.4 GHz", 116, 16, 2);
      else if (tool !== 0) label(name, 116, 16, name.length > 10 ? 1.5 : 2);
    }
    device.rects.forEach(([x, y, w, h], i) => {
      const chosen = focus === i;
      tile(device.rects[i], chosen);
      const cx = x + w / 2, cy = y + h / 2;
      if (!open) {
        const disabled = name === "Arrange" && (i === 2 || i === 3) && !device.neighbor(i === 2 ? -1 : 1);
        label(labels[i], cx, cy, labels[i].length * 9 <= w - 6 ? 1.5 : 1, disabled ? muted : text);
      } else if (name === "Remote" && i === 4) {
        label(labels[i], cx, 8, 1, accent);
        label("No remote configured", cx, 24);
      } else if (name === "Radios" && i >= 2) {
        if (i === 2) {
          label(s.energy ? "Channel >" : "Limit >", cx, 76, 1, muted);
          label(String(s.energy?.channel ?? device.threshold), cx, 89, 1.5, high ? accent : text);
        }
      } else if (name === "Music") {
        const dim = i < 8 ? !device.melody[i] : i === 8 ? !device.melody.some(Boolean) :
          running || device.bpm === (i === 9 ? 60 : 180);
        label(labels[i], cx, cy, 1.5, i === s.beat ? accent : dim ? muted : text);
        if (i === s.beat) rect(x + 9, y + 23, w - 18, 2, accent);
      } else if (tool === 4) {
        label(labels[i], cx, y + 14, 1.5);
        label(active === i ? "Checking..." : "Idle", cx, y + 32, 1, chosen ? accent : text);
      } else {
        let value = labels[i];
        if (name === "Library" && i < 2) value += "  " + (i ? "Night" : theme.name);
        const disabled = tool === 0 || value === "-" ||
          (name === "Radio Settings" && (i === 3 && !device.radio.france || i === 4 && !device.radio.antenna)) ||
          (name === "Home" && i > 0 && !s.lamp) ||
          (name === "Mesh" && (i === 1 ? running : i > 1 && !running)) ||
          (name === "Radio Pair" && (i === 1 ? running : i === 2 && !running)) ||
          (name === "Meshtastic" && (i > 0 && !running || i === 1 && !(s.inbox?.length > 32))) ||
          (name === "LoRaWAN" && i > 0 && active !== i - 1) ||
          (name === "FSK" && (i >= 4 || (i === 3 ? !running : i > 0 && running))) ||
          ((name === "Media" || name === "Air Mouse") && i > 0 && !(s.enabled || (running && i === 1))) ||
          (name === "LoRa Chat" && i > 1 && !running) ||
          (name === "Update" && i === 1 && !running) ||
          (name === "Library" && (i < 2 ? running : i === 3 && !running));
        const small = ((name === "Walkie" && running || name === "LoRa Chat") && value.length > 5) ||
          name === "Meshtastic" || (name === "Radio Settings" && i < 3) || (name === "Library" && i < 2);
        const size = !running && demoNames.includes(name) ? 2 : name === "Mesh" ? 1.25 : small ? 1 :
          value === "802.15.4" ? 1.25 : value === "Beacon" || tool >= 7 ? 1.5 : 2;
        label(value, cx, cy, size, disabled ? muted : tool === 3 && chosen ? accent : text, w - 8);
      }
    });
    if (!open) return;
    if (name === "Radio Settings") {
      label("TX left 36000 / 36000 ms", 120, 41, 1, accent);
      label("Private link 868.3 MHz  0 dBm", 120, 56, 1, muted);
    }
    if (name === "Home") {
      if (s.lamp) {
        label("Home   Light " + s.lamp, 120, 43, 2, good);
        label("Sensor  21 C", 120, 64, 1.5);
        label("Simulation only", 120, 82, 1.25, muted);
      } else {
        label(!running ? "Select Read" : active ? "Checking result..." : "Reading...", 120, 48, 1.5, accent);
        label("Simulation only", 120, 74, 1.5);
      }
    }
    if (name === "Music") {
      label(device.bpm + " BPM", 150, 108, 1.5);
      label(device.sound ? ["", "Low", "Mid", "High"][device.volume] : "Muted", 150, 123, 1.25, device.sound ? muted : accent);
    }
    if (tool === 3) wolf();
    if (tool === 1) label("Sensor unavailable", 85, 83, 1.5);
    if (tool === 2) {
      rect(4, 35, 232, 96, panel, 8);
      label("Charge", 62, 49, 1, muted);
      label("Voltage", 178, 49, 1, muted);
      label("78%", 62, 73, 4);
      label("3.95 V", 178, 73, 2);
      rect(16, 95, 208, 1, line);
      label("Discharging", 120, 113, 2);
    }
    if (s.pulse) {
      const { trace, peaks, alert } = s.pulse;
      label("Listening", high ? 44 : 62, 46, high ? 1.25 : 1.5, good);
      if (high) label("HIGH", 96, 46, 1.25, accent);
      label(trace.at(-1).dbm + " dBm", 62, 65, 2, high ? accent : text);
      // WFY1 sequences start with Idle (0) and include Wake (7).
      miniWolf(theme.sequences[alert ? 7 : 0][0]);
      if (alert) {
        for (const x of [119 + 22, 119 + 29]) {
          for (let row = 0; row <= 10; row++) {
            const half = Math.floor(row / 4);
            rect(x - half, 46 + row, 1 + 2 * half, 1, accent);
            if (row >= 6 && row <= 9) rect(x, 46 + row, 1, 1, text);
          }
        }
      }
      rect(10, 80, 150, 24, bg);
      trace.forEach(({ dbm, peak }, i) => {
        const height = 1 + Math.floor(23 * Math.max(0, Math.min(80, dbm + 120)) / 80);
        rect(10 + 3 * (traceWidth - trace.length + i), 104 - height, 2, height, peak ? accent : good);
      });
      if (s.showPeaks) {
        label("Peaks >", 31, 120, 1, muted);
        for (let i = 0; i < 3; i++) label(String(peaks[i] ?? "--"), 70 + 36 * i, 120, 1.25);
      } else stats(s.pulse, 105);
    } else if (name === "Radios") {
      const e = s.energy;
      const power = (e?.dbm ?? "--") + " dBm";
      if (s.historyPage) {
        const summary = device.history[s.historyPage - 1];
        label(e ? "802.15.4 Ch " + e.channel + "  " + power : "LoRa history (dBm)", 85, 47, e ? 1 : 1.25, good);
        label("LoRa " + s.historyPage + "/" + device.history.length + "  " + summary.count + " samples >", 85, 63);
        stats(summary, 74);
      } else if (e) {
        label("Ch " + e.channel, 37, 46, 1.5, good);
        label(power, 112, 46, 1.5);
        rect(10, 55, 150, 18, bg);
        for (let ch = 11; ch <= 26; ch++) {
          const x = 14 + (ch - 11) * 9;
          if (e.channels[ch]) {
            const height = 1 + Math.floor(13 * Math.max(0, Math.min(80, e.channels[ch].mean + 120)) / 80);
            rect(x, 69 - height, 7, height, ch === e.channel ? accent : good);
          }
          rect(x, 71, 7, 2, ch === e.channel ? text : muted);
        }
        stats(e.channels[e.channel], 74);
      } else {
        label(s.timedOut ? "Timed out" : "Radios off", 85, 52, 2, s.timedOut ? accent : text);
        label("Listen up to 1 min", 85, 73, 1.25);
        label(device.history.length ? "LoRa history >" : "No history", 85, 91, 1, muted);
      }
      label("LoRa needs antenna", 85, 113, 1.25, accent);
    } else if (s.share && active === 0) {
      rect(4, 35, 162, 96, panel, 8);
      const finding = s.share === 117;
      label(finding ? "Here I am!" : "Wi-Fi: Wolfy", 85, 50, 2, finding ? accent : good);
      label("Password", 85, 70, 1, muted);
      label("EXAMPLE ONLY", 85, 88, 2);
      label("Simulation only", 85, 114, 1.5);
    } else if (s.share && active === 2) {
      rect(4, 35, 162, 96, panel, 8);
      label("Beacon on", 85, 51, 2, good);
      label("Wolfy-DEB064", 85, 76, 2);
      label("Simulation only", 85, 98);
      label("Until blank or 2 min", 85, 116, 1, muted);
    } else if (tool === 5 || tool === 7) {
      rect(4, 35, 162, 96, panel, 8);
      const lines = tool === 5 ? ["Sharing off", s.timedOut ? "Timed out" : "Share battery", "Until blank or 2 min"] :
        ["Active theme", theme.name, "Choose USB or Wi-Fi"];
      if (active >= 0) {
        lines[0] = tools[tool].labels[active];
        lines[1] = "Simulation only";
      }
      label(lines[0], 85, 53, 2, active >= 0 ? good : text);
      label(lines[1], 85, 80, 1.5, text, 150);
      label(lines[2], 85, 113, 1, tool === 5 ? muted : accent);
    }
    if (tool === 8) {
      const values = ["160 KiB", "16384 KiB", "32.0 C", "0d 00:01:30", device.utc < 0 ? "Unset" : time(device.utc), "Off"];
      ["Free RAM", "Flash", "Chip temp", "Uptime", "Time UTC", "Radio"].forEach((name, i) => {
        const x = 4 + i % 2 * 119, y = 33 + Math.floor(i / 2) * 34;
        rect(x, y, 113, 30, panel, 5);
        label(name, x + 56, y + 6, 1, muted);
        label(values[i], x + 56, y + 21, 1.5);
      });
    }
    if (name === "Focus") {
      const elapsed = running || s.paused;
      const minutes = s.mode === 1 ? s.minutes || 5 : 25;
      const time = String(minutes - (elapsed ? 1 : 0)).padStart(2, "0") + (elapsed ? ":52" : ":00");
      label(["Pomodoro", "Timer", "Stopwatch"][s.mode || 0], 85, 43, 1.5);
      label(s.mode === 2 ? (elapsed ? "00:00:08" : "00:00:00") : time, 85, 66, 3);
      label(running ? "Running" : s.paused ? "Paused" : "Ready", 85, 89, 1.5, muted);
    }
    if (name === "Motion") {
      label("Est. steps", 85, 45, 1.5, muted);
      label(String(s.steps || 0), 85, 71, 3);
      label(running ? "Moving" : "Stopped", 85, 98, 2, accent);
      label(running ? "1.21 g" : "-", 85, 120, 1.5);
    }
    if (name === "Games") {
      if (!running) {
        label(s.echo ? "Echo Pass" : "Moon Net", 85, 49, 2);
        label(s.echo ? "Repeat 4 arrows" : "Catch 4 moons", 85, 76, 1.5, accent);
        label("Tilt or use Left / Right", 85, 100);
        label("Level between tilts", 85, 118, 1, muted);
      } else {
        label("1/4", 29, 42, 1.5);
        label("Tilt or buttons", 110, 42, 1, muted);
        if (s.echo) {
          label("Remember", 85, 64, 1.5);
          [">", "<", "<", ">"].forEach((arrow, i) => {
            rect(8 + 40 * i, 78, 34, 34, panel, 6);
            label(arrow, 25 + 40 * i, 95, 3);
          });
          rect(8, 120, 112, 6, accent);
        } else {
          for (let i = 0; i < 3; i++) rect(6 + 54 * i, 53, 50, 76, panel, 5);
          rect(132, 76, 14, 14, accent, 7);
          const x = 14 + 54 * s.lane;
          rect(x, 120, 34, 5, text);
          rect(x, 114, 4, 6, text);
          rect(x + 30, 114, 4, 6, text);
        }
      }
    }
    if (name === "Scope") {
      label(running ? "Live" : s.trace ? "Held" : "HAT ADC", 51, 44, 1.5, muted);
      const low = s.auto && s.trace ? 1280 : 0;
      const high = low ? 2815 : 4095;
      label(String(high), 18, 61);
      label(String(low), 18, 110);
      rect(35, 55, 130, 61, panel);
      rect(35, 85, 130, 1, line);
      let value = "-", previous;
      for (let i = 0; s.trace && i < 64; ++i) {
        value = Math.round(2048 + 720 * Math.sin(i * (s.d3 ? 0.4 : 0.2)));
        const y = 114 - Math.round((value - low) * 58 / (high - low));
        previous ??= y;
        rect(36 + 2 * i, Math.min(previous, y), 2, Math.abs(previous - y) + 1, good);
        previous = y;
      }
      label(String(value), 132, 44, 2);
      label("Raw counts / ~50 ms each", 85, 125, 1, muted);
    }
    if (name === "Sensors") {
      label("Qwiic 0x" + ["48", "4A", "4B"][s.address || 0], 85, 45, 1.5, muted);
      label(running ? "TMP117" : "TMP116 / TMP117", 85, 67, 1.5);
      label(running ? "23.50 C" : "Ready", 85, 93, 2, accent);
      label(running ? "Polling" : "Off", 85, 119, 1.5, muted);
    }
    if (name === "Air Mouse" || name === "Media") {
      const enabled = s.action || (name === "Media" ? "Media active" : "Pointing");
      label(!running ? "Pair your computer" : "Demo: " + (s.enabled ? enabled : "Paired"), 120, 48, 1.5, accent);
    }
    if (name === "Walkie" || name === "LoRa Chat") {
      const chat = name === "LoRa Chat";
      if (running) {
        const sides = s.side ? "B > A" : "A > B";
        const status = chat ? "Demo " + sides + "  " + (s.chatStatus || "Local only") :
          sides + (s.sent ? "  Sent locally" : "  Demo") + "  RF locked";
        label(status, 120, 39, 1, accent);
        label("In", 17, 52, 1, muted);
        label(s.inbox[s.side] || "-", 133, 52, chat ? 1 : 1.5);
        label("Out", 17, 66, 1, muted);
        label(s.draft || "-", 133, 66, chat ? 1 : 1.5);
      } else if (chat && !device.demo) {
        label(s.chatStatus || "Attach LoRa antenna", 120, 43, 1.5, accent);
        label("LoRa TX locked", 120, 63, 1.5);
      } else {
        label(chat ? s.chatStatus || "Local demo" : "Local demo", 120, 44, chat ? 1.5 : 2, accent);
        label(chat ? "Radio off" : s.chatStatus || "Radio off", 120, chat ? 63 : 67, 1.5);
      }
    }
    if (name === "Meshtastic") {
      if (running) {
        label("Public LongFast  " + s.status, 120, 39, 1, accent);
        label("In", 17, 52, 1, muted);
        label(s.inbox?.slice(s.offset, s.offset + 32) || "-", 133, 52, 1);
        label("Out", 17, 66, 1, muted);
        label(s.draft || "-", 133, 66, 1);
      } else {
        label("Public text  EU868 LongFast", 120, 43, 1, accent);
        label(s.status || "Open Radio Settings", 120, 63, 1.5);
      }
    }
    if (name === "LoRaWAN") {
      label("EU868 OTAA", 85, 46, 1.5, muted);
      label(active === 1 ? "Demo joined" : running ? "Antenna OK" :
        s.sent ? "Demo sent" : "Confirm antenna", 85, 70, 1.5, accent);
      label("Battery 78%", 85, 96, 1.5);
      label("Private network", 85, 118, 1, muted);
    }
    if (name === "Radio Pair") {
      label(s.status || "Chat and Mesh", 120, 45, 1.5, accent);
      label("Pair two owned boards via Mac", 120, 70, 1, muted);
    }
    if (name === "Mesh") {
      const status = s.inbox ? "Demo: A > relay > B" : running ? "Demo ready" :
        s.timedOut ? "Timed out" : s.status || "Confirm antenna";
      label(!running && device.demo && !s.timedOut && !s.status ? "Local demo" : status, 120, 43, 1.5, accent);
      label(running ? s.inbox || "Radio off" : device.demo ? "Radio off" : "Owned nodes only", 120, 63, 1, muted);
      if (running) label(phrases[s.phrase], 120, 84, 1.5);
    }
    if (name === "FSK") {
      label(running ? "Demo RX  TX locked" : "Attach antenna  TX locked", 120, 41, 1, accent);
      label("In " + (running ? "42" : "-") + "    Out " + (s.byte || 0), 120, 58, 1.5);
    }
    if (name === "Library") {
      label(running ? "Demo: restore settings?" : s.slot ? "Night" : theme.name, 120, 44, 1.5, accent);
    }
    if (name === "Update") {
      label("Wolfy:Nesso-N1:build=1", 120, 44, 1, muted);
      label(running ? "Demo: verified v2" : s.done ? "Simulation complete" : "Signed firmware only", 120, 70, 1.5, accent);
    }
  }
  return { Device, Touch, bindControls, render, pulseMs, toolCount: tools.length };
})();

if (typeof module !== "undefined") module.exports = Preview;
