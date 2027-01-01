// Shows the reading planet of the Pala with the pictures of feedbackplanet.
// The app calls show(planet), hover(x, y), leave(), tap(x, y) and picture(planet);
// the format of planet comes from tools/pala_planet.py.
"use strict";

const PLOTS = 6;          // books per world, one every 60 degrees
const TURN_MS = 300000;   // one slow turn of the planet
// Style of a world: green, winter, desert, sea, moon, night (WorldStyle in the firmware)
const WORLDS = [
  { planet: "magr" },
  { planet: "vebl", filter: "brightness(1.22) saturate(.75)" },
  { planet: "saye" },
  { planet: "nebl", filter: "saturate(2.1) brightness(1.02)" },
  { planet: "mobl", filter: "saturate(.25)" },
  { planet: "mapu" },
];
// Where things of the sky sit and how much has to be built first (drawPlanetSky)
const SKY_AT = [[122, 92, 2], [396, 98, 6], [78, 372, 12], [432, 408, 20], [462, 262, 30]];
const STARS = [[118, 36], [388, 28], [-14, 226], [502, 158], [110, 462], [384, 466]];

const $ = id => document.getElementById(id);
const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
let planet = null, world = 0, turn = null, shownKeys = new Set();

function layer(parent, src, angle, key) {
  const img = new Image();
  img.src = src;
  return place(parent, img, angle, key);
}

// Whatever is new since the last time pops up like in feedbackplanet
function place(parent, element, angle, key) {
  element.className = "layer" + (key && !shownKeys.has(key) ? " appear" : "");
  element.style.transform = `rotate(${angle}deg)`;
  if (key) shownKeys.add(key);
  parent.append(element);
  return element;
}

function random(seed) {
  let s = seed * 7919 + 13;
  return () => (s = (s * 16807 + 11) % 2147483647) / 2147483647;
}

// Not read for a long time: broken top, cracks, boards and rubble
function ruin(code, stage, box, damage, seed) {
  const canvas = document.createElement("canvas");
  canvas.width = canvas.height = 1000;
  const g = canvas.getContext("2d");
  const img = new Image();
  img.onload = () => {
    const rnd = random(seed + 1), side = rnd() < .5 ? -1 : 1;
    const [left, top, right] = box, ground = 141, width = right - left, height = ground - top, mid = (left + right) / 2;
    const big = height > 34;
    const cut = big ? top + height * [0, .06, .2, .34][damage] : top - 4;
    g.scale(2, 2);
    g.lineJoin = g.lineCap = "round";
    const edge = [];
    for (let x = left - 6, up = true; x < right + 12; x += 7, up = !up) {
      const slope = big ? side * (x - mid) / width * height * .16 * damage : 0;
      edge.push([x, cut + slope + (big ? (up ? -1 : 1) * (2 + rnd() * 3) : 0)]);
    }
    g.save();
    g.beginPath();
    g.moveTo(left - 6, 260);
    edge.forEach(p => g.lineTo(...p));
    g.lineTo(right + 12, 260);
    g.clip();
    g.filter = `saturate(${1 - damage * .2})`;
    g.drawImage(img, 0, 0, 500, 500);
    g.filter = "none";
    // Everything below only on the building itself
    g.globalCompositeOperation = "source-atop";
    const line = (points, w, color) => {
      g.beginPath();
      points.forEach((p, i) => i ? g.lineTo(...p) : g.moveTo(...p));
      g.lineWidth = w;
      g.strokeStyle = color;
      g.stroke();
    };
    if (big) line(edge, 5, "#2b2430");
    for (let i = 0; i < (damage > 2 && width > 45 ? 2 : 1); i++) {
      const x = mid + side * width * (i ? -.28 : .14), length = height * (.28 + .1 * damage), points = [];
      for (let n = 0; n < 6; n++) points.push([x + (n % 2 ? 3 : -3) + rnd() * 2, cut + n * length / 5]);
      line(points, 4.5, "rgb(255 255 255 / .55)");
      line(points, 2.2, "#2b2430");
    }
    if (damage > 1 && big) {
      const w = Math.min(13, Math.max(8, width * .16)), x = mid - side * width * .2, y = ground - Math.max(w + 6, (ground - cut) * .34);
      for (const d of [-1, 1]) {
        line([[x - w, y - d * w * .6], [x + w, y + d * w * .6]], 7, "#2f2016");
        line([[x - w, y - d * w * .6], [x + w, y + d * w * .6]], 4, "#a9784f");
      }
    }
    g.restore();
    for (let i = 0; i <= damage; i++) {
      const r = 3 + rnd() * 2.5;
      g.beginPath();
      g.arc(mid + side * (width / 2 + 5 + i * 8), 139 + i * i * .35, r, 0, 7);
      g.fillStyle = "#a9b7bd";
      g.fill();
      g.lineWidth = 1.8;
      g.strokeStyle = "#5a6b73";
      g.stroke();
    }
  };
  img.src = `art/buildings/${code}${stage}.png`;
  return canvas;
}

const svg = inner => "data:image/svg+xml," + encodeURIComponent(
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 500 500" fill="none" stroke-linecap="round" stroke-linejoin="round">${inner}</svg>`);
const BARE_TREE = svg(`<path d="M250 148V98M250 128l-13-14M250 119l12-13M250 107l-8-10M237 114v-8M262 106l1-9" stroke="#50382a" stroke-width="4"/>`);
const SIGN = svg(`<path d="M250 146V112" stroke="#50382a" stroke-width="4"/><rect x="236" y="90" width="28" height="25" rx="4" fill="#ffb07c" stroke="#96694d" stroke-width="2.5"/>
  <path d="M245.500 99.500a4.500 4.500 0 1 1 6.500 4c-1.500 .8-2 1.500-2 3M250 110v.1" stroke="#96694d" stroke-width="2.600"/>`);

function draw() {
  const style = WORLDS[planet.worlds[world]] || WORLDS[0];
  const from = turn ? turn.currentTime : null;
  const surface = document.createElement("div");
  surface.className = "surface";
  $("world").replaceChildren(surface);
  const sites = planet.sites.slice(world * PLOTS, (world + 1) * PLOTS);
  const tree = (site, k, slot, angle) => {
    if (site.green[slot] === null) return;
    const src = site.damage > 2 ? BARE_TREE : `art/plants/${DATA.trees[site.green[slot]]}.png`;
    layer(surface, src, angle, `${world}/${k}/tree${slot}`);
  };

  // Same order as in feedbackplanet: trees, buildings, trees, planet, bushes
  sites.forEach((site, k) => { tree(site, k, 0, k * 60 - 18); tree(site, k, 1, k * 60 + 18); });
  sites.forEach((site, k) => {
    const building = DATA.buildings[site.building];
    if (!building) return layer(surface, SIGN, k * 60, `${world}/${k}/sign`);
    const [code, , boxes] = building, stage = Math.max(1, site.stage), key = `${world}/${k}/${code}${stage}`;
    if (site.damage) place(surface, ruin(code, stage, boxes[stage - 1], site.damage, world * PLOTS + k), k * 60, key);
    else layer(surface, `art/buildings/${code}${stage}.png`, k * 60, key);
  });
  sites.forEach((site, k) => tree(site, k, 2, k * 60 + 30));
  layer(surface, `art/planets/${style.planet}.png`, 0, `${world}/planet`).style.filter = style.filter || "";
  sites.forEach((site, k) => {
    if (site.green[3] !== null) layer(surface, `art/plants/${DATA.bushes[site.green[3]]}.png`, k * 60, `${world}/${k}/bush`);
    // Small things stand beside the building, not in front of it
    const box = DATA.buildings[site.building]?.[2][Math.max(1, site.stage) - 1] || [235, 0, 265];
    const beside = width => Math.min(23, (width + 23) / 1.9);
    const right = beside(box[2] - 250), left = beside(250 - box[0]);
    const third = right + (sites[(k + 1) % PLOTS] ? 16 : 20);
    site.finds.forEach((find, f) => {
      if (find < DATA.finds.length) layer(surface, `art/buildings/find_${String(find).padStart(2, "0")}.png`, k * 60 + [right, -left, third][f], `${world}/${k}/find${find}`);
    });
  });

  // The more is built, the more is going on up there; one star per finished book
  const built = sites.reduce((sum, s) => sum + s.stage + s.green.filter(g => g !== null).length, 0);
  $("sky").replaceChildren(...DATA.sky.flatMap(([name, sheet, [x, y], half], i) => {
    if (built < SKY_AT[i][2]) return [];
    const thing = document.createElement("div");
    thing.className = `thing ${name}`;
    // Their underside faces the planet, like everything standing on it: turn them by as much as they moved around it.
    // The satellite's dish looks sideways in the picture, so it gets a quarter turn more.
    const around = (px, py) => Math.atan2(px - 250, 250 - py) * 180 / Math.PI;
    thing.style.rotate = `${around(SKY_AT[i][0], SKY_AT[i][1]) - around(x, y) + (name === "satellite" ? 90 : 0)}deg`;
    thing.style.cssText += `;left:${SKY_AT[i][0] - half}px;top:${SKY_AT[i][1] - half}px;width:${half * 2}px;height:${half * 2}px;` +
      `background-image:url(art/sky/${sheet}.png);background-position:${half - x}px ${half - y}px;animation-delay:${-i * 3.1}s`;
    return thing;
  }));
  $("stars").replaceChildren(...sites.filter(s => s.permille >= 1000).map((_, i) => {
    const star = document.createElement("div");
    star.className = "star";
    star.style.cssText = `left:${STARS[i][0]}px;top:${STARS[i][1]}px;animation-delay:${-i * 1.3}s`;
    return star;
  }));

  turn = surface.animate([{ transform: "rotate(0deg)" }, { transform: "rotate(360deg)" }], { duration: TURN_MS, iterations: Infinity });
  // The book read last starts at the top
  const last = Math.floor(planet.last / PLOTS) === world ? planet.last % PLOTS : 0;
  turn.currentTime = from ?? (1 - last / PLOTS) * TURN_MS;
  if (still) turn.pause();

  const nav = document.querySelector("nav"), count = planet.worlds.length;
  nav.classList.toggle("single", count < 2);
  $("dots").replaceChildren(...planet.worlds.map((_, i) => Object.assign(document.createElement("i"), { className: i === world ? "on" : "" })));
}

function go(step) {
  if (!planet || planet.worlds.length < 2) return;
  world = (world + step + planet.worlds.length) % planet.worlds.length;
  shownKeys = new Set();
  turn = null;
  leaveTip();
  draw();
}

function show(next) {
  const fresh = !planet;
  const wanted = next || { worlds: [0], sites: [], last: 0, finds: 0 };
  if (!fresh && JSON.stringify(wanted) === JSON.stringify(planet)) return;
  const moved = fresh || wanted.last !== planet.last || world >= wanted.worlds.length;
  planet = wanted;
  if (moved) {
    const to = Math.floor(planet.last / PLOTS);
    if (to !== world || fresh) turn = null;
    world = to;
  }
  $("hint").replaceChildren();
  if (!planet.sites.length) {
    const span = document.createElement("span");
    span.textContent = "Lies auf dem Pala, dann wächst er";
    $("hint").append(span);
  }
  leaveTip();
  draw();
}

// For the widget on the iPhone: nothing but the planet, 620 x 620. Resolves once it can be photographed.
async function picture(next) {
  document.body.classList.add("picture");
  show(next);
  turn.pause();
  const sky = [...document.querySelectorAll(".thing")].map(t => Object.assign(new Image(), { src: t.style.backgroundImage.slice(5, -2) }));
  await Promise.all([...document.images, ...sky].map(img => img.decode().catch(() => {})));
  await new Promise(done => setTimeout(done, 400));   // damaged buildings are drawn after loading
}

function leaveTip() {
  $("tip").classList.remove("on");
  if (turn && !still) turn.play();
}

function leave() {
  document.body.classList.remove("near");
  if (planet) leaveTip();
}

function hover(x, y) {
  document.body.classList.add("near");
  if (!planet) return;
  const box = $("float").getBoundingClientRect();
  const scale = box.width / 500;   // back to the size of the pictures
  const dx = (x - box.left) / scale - 250, dy = (y - box.top) / scale - 250, far = Math.hypot(dx, dy);
  const angle = Math.atan2(dx, -dy) * 180 / Math.PI - (turn.currentTime / TURN_MS * 360) % 360;
  const k = Math.round(((angle % 360) + 360) % 360 / 60) % PLOTS;
  const site = planet.sites[world * PLOTS + k];
  const off = Math.abs((((angle - k * 60) % 360) + 540) % 360 - 180);
  const top = site && DATA.buildings[site.building] ? 250 - DATA.buildings[site.building][2][Math.max(1, site.stage) - 1][1] : 160;
  if (!site || far < 80 || far > Math.max(180, top + 15) || off > 26) return leaveTip();
  turn.pause();
  const tip = $("tip"), percent = document.createElement("b");
  percent.textContent = site.permille >= 1000 ? "✓" : `${Math.floor(site.permille / 10)} %`;
  const title = document.createElement("span");
  title.textContent = site.title || "Buch";
  tip.replaceChildren(title, percent);
  tip.classList.add("on");
}

function tap(x, y) {
  const button = document.elementFromPoint(x, y)?.closest("button");
  if (button) button.click();
}

$("prev").onclick = () => go(-1);
$("next").onclick = () => go(1);
