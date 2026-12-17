"use strict";

// Match Layout.h and Screens.h in landscape pixels. This is a local simulation.
const Preview = (() => {
  const names = ["Remote", "Level", "Battery", "Wolfy", "Ports", "Nearby", "Radios", "Themes", "System"];
  const rows = [[101, 33, 135, 30], [101, 67, 135, 30], [101, 101, 135, 30]];
  const grid = [[4, 35, 113, 46], [123, 35, 113, 46], [4, 85, 113, 46], [123, 85, 113, 46]];
  const pair = [[170, 35, 66, 46], [170, 85, 66, 46]];
  const buttons = [grid, pair, [], rows, grid, pair, pair,
    [[170, 35, 66, 30], [170, 68, 66, 30], [170, 101, 66, 30]], []];
  const labels = [
    ["Power", "Mute", "Vol -", "Vol +"], ["Zero", "Reset"], [], ["Pet", "Howl", "Sound"],
    ["Qwiic", "Grove", "HAT D2/D3", "USB stream"], ["Wi-Fi", "BLE"], ["LoRa", "802.15.4"],
    ["USB", "Wi-Fi", "Reset"], []
  ];

  class Device {
    tool = 0;
    open = false;
    focus = 0;
    active = -1;
    sound = false;

    get page() { return Math.floor(this.tool / 4); }
    get rects() {
      if (this.open) return buttons[this.tool];
      if (!this.page) return [...rows, [4, 33, 92, 98]];
      return grid.slice(0, names.length - this.page * 4);
    }
    get description() {
      if (!this.open) return "Launcher " + (this.page + 1) + " · " + names[this.tool];
      return [names[this.tool], labels[this.tool][this.focus]].filter(Boolean).join(" · ");
    }
    hit(x, y) {
      function inside([a, b, w, h]) { return x >= a && x < a + w && y >= b && y < b + h; }
      if (inside(this.open ? [0, 0, 48, 32] : [101, 0, 76, 27])) return this.open ? "back" : "page";
      const i = this.rects.findIndex(inside);
      if (i !== -1) return this.open ? i : this.page * 4 + i;
    }
    press(key) {
      if (key === "next") {
        if (!this.open) this.tool = (this.tool + 1) % names.length;
        else if (this.rects.length) this.focus = (this.focus + 1) % this.rects.length;
      } else if (key === "back") {
        this.open = false;
        this.active = -1;
      } else if (key === "page") {
        this.tool = (this.page + 1) * 4;
        if (this.tool >= names.length) this.tool = 0;
      } else if (!this.open) {
        this.tool = key === "select" ? this.tool : key;
        this.open = true;
        this.focus = this.tool === 0 ? 3 : 0;
      } else if (this.rects.length) {
        if (key !== "select") this.focus = key;
        if (this.tool === 3) {
          if (this.focus === 2) this.sound = !this.sound;
          else return this.focus === 0 ? "Happy" : "Howl";
        }
        this.active = this.focus === this.active ? -1 : this.focus;
      }
    }
  }

  function render(ctx, device, theme, frame, art) {
    const { tool, page, open, focus, active, sound } = device;
    const [bg, panel, selected, accent, text, muted, line, success] = theme.palette.map(Studio.hex);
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
    function wolf() {
      ctx.drawImage(art[frame], 10, 33);
      ctx.drawImage(art[19], 14, 113);
      label(open ? "Twist" : "Wolfy", 60, 121, 1, !open && tool === 3 ? text : muted);
    }

    rect(0, 0, 240, 135, bg);
    label("78%", 197, 16);
    rect(213, 10, 20, 12, text, 2);
    rect(214, 11, 18, 10, bg);
    rect(233, 14, 2, 4, text);
    rect(215, 12, 13, 8, good);
    if (!open) {
      label("WOLFY", 44, 14, 2.5, accent);
      rect(101, 2, 76, 23, selected, 6);
      label((page + 1) + "/3 >", 139, 14, 1.5, accent);
      rect(4, 27, 232, 1, accent);
    } else {
      label("< Back", 24, 16);
      label(tool === 0 ? "No remote configured" : names[tool], 116, 16, tool === 0 ? 1 : 2);
    }
    device.rects.forEach(([x, y, w, h], i) => {
      const index = page * 4 + i;
      const chosen = open ? focus === i : tool === index;
      if (chosen) {
        rect(x, y, w, h, accent, 8);
        rect(x + 2, y + 2, w - 4, h - 4, selected, 6);
      } else if (open || index !== 3) rect(x, y, w, h, panel, 8);
      const cx = x + w / 2, cy = y + h / 2;
      if (!open) {
        if (index === 3) return wolf();
        if (index < 8) ctx.drawImage(art[16 + index], x + 10, cy - 8);
        const offset = index === 8 ? 0 : page ? 32 : 36;
        const width = page ? (index === 8 ? w : 72) : names[index].length * 12;
        label(names[index], x + offset + width / 2, cy, 2, chosen ? accent : text, width);
      } else if (tool === 4) {
        label(labels[tool][i], cx, y + 14, 1.5);
        label(active === i ? "Checking..." : "Idle", cx, y + 32, 1, chosen ? accent : text);
      } else {
        let value = labels[tool][i];
        if (tool === 3 && i === 2) value += sound ? " on" : " off";
        if (tool >= 5 && i === active && i !== 2) value = "Stop";
        label(value, cx, cy, tool === 7 ? 1.5 : 2,
          tool === 0 ? muted : tool === 3 && chosen ? accent : text, w - 8);
      }
    });
    if (!open) return;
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
    if (tool >= 5 && tool <= 7) {
      rect(4, 35, 162, 96, panel, 8);
      const lines = tool === 5 ? ["Sharing off", "Share battery", "Until blank or 2 min"] :
        tool === 6 ? ["Radios off", "Listen up to 1 min", "Attach LoRa antenna"] :
        ["Active theme", theme.name, "Choose USB or Wi-Fi"];
      if (active >= 0) {
        lines[0] = labels[tool][active];
        lines[1] = "Simulation only";
      }
      label(lines[0], 85, 53, 2, active >= 0 ? good : text);
      label(lines[1], 85, 80, 1.5, text, 150);
      label(lines[2], 85, 113, 1, tool === 5 ? muted : accent);
    }
    if (tool === 8) {
      const values = ["160 KiB", "16384 KiB", "32.0 C", "0d 00:01:30", "Unset", "Off"];
      ["Free RAM", "Flash", "Chip temp", "Uptime", "Time UTC", "Radio"].forEach((name, i) => {
        const x = 4 + i % 2 * 119, y = 33 + Math.floor(i / 2) * 34;
        rect(x, y, 113, 30, panel, 5);
        label(name, x + 56, y + 6, 1, muted);
        label(values[i], x + 56, y + 21, 1.5);
      });
    }
  }
  return { Device, render };
})();

if (typeof module !== "undefined") module.exports = Preview;
