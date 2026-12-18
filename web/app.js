const $ = selector => document.querySelector(selector);
const {nodes, layers, places, moon, sunset, coords} = campus;
const start = $('#start'), end = $('#end'), result = $('#result'), floor = $('#floor');
const canvas = $('canvas'), ctx = canvas.getContext('2d'), image = new Image();
const names = new Map();
function register(name, id) {
  if (!name) return;
  if (!names.has(name)) names.set(name, new Set());
  names.get(name).add(id);
}
for (const [place, entrance, id] of places) {
  register(place, id);
  register(entrance, id);
}
for (const name of names.keys()) $('#places').append(new Option(name, name));
nodes.forEach(({id, layer}, i) => {
  if (i === moon) return;
  register(id, i);
  if (!layer) register(id.split('/')[1], i);
});
function resolve(text) {
  text = text.trim();
  if (/^(月球|(?:outdoor\/)?moon)$/i.test(text)) return new Set([moon]);
  return names.get(text);
}

// Multi-source Dijkstra chooses the best entrance at both ends.
function route(from, to, metric) {
  const cost = nodes.map(() => Infinity), prev = [], pending = new Set(from);
  for (const id of from) cost[id] = 0;
  while (pending.size) {
    let u;
    for (const id of pending) if (u === undefined || cost[id] < cost[u]) u = id;
    pending.delete(u);
    if (to.has(u)) {
      const path = [u], steps = [];
      let distance = 0, time = 0;
      while (prev[u]) {
        const [parent, [, d, t, road]] = prev[u];
        distance += d;
        time += t;
        const name = road || '步行道';
        if (steps[0]?.name === name) steps[0].d += d;
        else steps.unshift({name, d});
        path.unshift(parent);
        u = parent;
      }
      return {path, distance, time, steps};
    }
    for (const edge of nodes[u].edges) {
      const v = edge[0];
      if (v === moon && !to.has(moon)) continue;
      const next = cost[u] + edge[metric];
      if (next < cost[v]) {
        cost[v] = next;
        prev[v] = [u, edge];
        pending.add(v);
      }
    }
  }
}

// Same NOAA approximation as src/sunset.cpp, using the campus calendar date.
function sunsetPlan(seconds) {
  const now = Date.now(), day = new Date(now + 8 * 3600000);
  const midnight = day.setUTCHours(0, 0, 0, 0);
  const g = 2 * Math.PI / 365 * ((midnight - Date.UTC(day.getUTCFullYear(), 0, 1)) / 86400000);
  const {cos, sin, tan, acos} = Math, rad = Math.PI / 180, lat = coords[0] * rad;
  const eq = 229.18 * (.000075 + .001868*cos(g) - .032077*sin(g) - .014615*cos(2*g) - .040849*sin(2*g));
  const dec = .006918 - .399912*cos(g) + .070257*sin(g) - .006758*cos(2*g)
    + .000907*sin(2*g) - .002697*cos(3*g) + .00148*sin(3*g);
  const angle = acos(cos(90.833*rad)/(cos(lat)*cos(dec)) - tan(lat)*tan(dec))/rad;
  const set = midnight + (720 - 4*coords[1] - eq + 4*angle)*60000;
  const arrival = now + seconds*1000;
  const clock = ms => new Date(ms + 8*3600000).toISOString().slice(11,16);
  return '预计 ' + clock(arrival) + ' 到达 · 日落约 ' + clock(set) +
    (arrival > set ? '，已错过今日日落' : '，需等待约 ' + Math.round((set-arrival)/60000) + ' 分钟');
}

let mapLabels = [], path = [], zoom = 1, dx = 0, dy = 0, transform, target = end;
function draw() {
  if (!image.complete || !image.naturalWidth) return;
  mapLabels = [];
  const w = canvas.clientWidth, h = canvas.clientHeight, ratio = devicePixelRatio;
  canvas.width = w*ratio;
  canvas.height = h*ratio;
  const layer = +floor.value;
  const sky = !layer && path.includes(moon) ? 560 : 0;
  const scale = Math.min(w/image.width, h/(image.height+sky))*zoom;
  const left = (w-image.width*scale)/2+dx, top = (h-(image.height-sky)*scale)/2+dy;
  transform = {left, top, scale};
  ctx.scale(ratio,ratio);
  ctx.translate(left,top);
  ctx.scale(scale,scale);
  ctx.drawImage(image,0,0);
  function line(a,b) {
    ctx.moveTo(a.x,a.y);
    ctx.lineTo(b.x,b.y);
  }
  ctx.beginPath();
  nodes.forEach((a,i) => {
    if (a.layer !== layer || i === moon) return;
    for (const [j,,,road] of a.edges)
      if (j > i && j !== moon && nodes[j].layer === layer && road !== '足球场可步行区') line(a,nodes[j]);
  });
  ctx.strokeStyle='#145f5259';
  ctx.lineWidth=1.5/scale;
  ctx.stroke();
  ctx.beginPath();
  path.forEach((id,i) => {
    const a = nodes[id], b = nodes[path[i-1]];
    if (a.layer === layer && b?.layer === layer) line(a,b);
  });
  ctx.lineJoin=ctx.lineCap='round';
  for (const [color,size] of [['white',8],['#006b55',5]]) {
    ctx.strokeStyle=color;
    ctx.lineWidth=size/scale;
    ctx.stroke();
  }
  ctx.textAlign='center';
  ctx.font='bold '+ Math.min(14/scale,layer ? 14 : 42)+'px system-ui';
  for (const n of nodes) if (layer && n.layer === layer && n.label) {
    ctx.strokeStyle='white';
    ctx.lineWidth=3/scale;
    ctx.strokeText(n.label,n.x,n.y-6);
    ctx.fillStyle='#173a31';
    ctx.fillText(n.label,n.x,n.y-6);
  }
  if (!layer) {
    const used = [];
    ctx.font = '600 '+13/scale+'px system-ui';
    const marked = new Set();
    const labels = ['南门','食堂','汲学楼','图书馆','体育馆','北门','男生宿舍C栋','女生宿舍AB栋'];
    if (zoom > 1.3) labels.push(...places.filter(p=>!nodes[p[2]].layer).map(p=>p[0]));
    const selected = resolve(start.value);
    for (const name of labels) {
      if (marked.has(name) || !names.has(name)) continue;
      marked.add(name);
      const id = [...names.get(name)][0], n = nodes[id];
      const x = n.x*scale + left, y = n.y*scale + top - 17;
      const width = ctx.measureText(name).width*scale + 12;
      if (used.some(([a,b,c])=>Math.abs(y-b)<24 && Math.abs(x-a)<(width+c)/2+4)) continue;
      used.push([x,y,width]);
      mapLabels.push({x,y,width,name});
      const active = !path.length && selected?.has(id);
      ctx.fillStyle = active ? '#105747' : '#ffffffed';
      ctx.beginPath();
      ctx.roundRect(n.x-width/2/scale,n.y-30/scale,width/scale,21/scale,5/scale);
      ctx.fill();
      ctx.fillStyle = active ? 'white' : '#173a31';
      ctx.fillText(name,n.x,n.y-15/scale);
    }
  }
  path.forEach((id,i) => {
    const n=nodes[id];
    if (n.layer !== layer || (nodes[path[i-1]]?.layer === layer && nodes[path[i+1]]?.layer === layer)) return;
    ctx.beginPath();
    ctx.arc(n.x,n.y,11/scale,0,2*Math.PI);
    ctx.fillStyle=i ? '#c95322' : '#105747';
    ctx.fill();
    ctx.fillStyle='white';
    ctx.font='bold '+12/scale+'px system-ui';
    ctx.fillText(id===moon?'☾':!i?'起':i===path.length-1?'终':'换',n.x,n.y+4/scale);
  });
}
function reset() {
  zoom=1;
  dx=dy=0;
  $('#moon').hidden=true;
  draw();
}
function show(layer) {
  floor.value=layer;
  transform=null;
  image.src=layers[layer][1];
  reset();
}
layers.forEach(([name],i) => floor.add(new Option(i ? name : '室外全图',i)));
floor.onchange=()=>show(+floor.value);
image.onload=draw;
image.onerror=()=>result.textContent='地图加载失败，请检查部署目录中的图片。';
new ResizeObserver(draw).observe(canvas);
show(0);
$('#plus').onclick=()=>{zoom=Math.min(8,zoom*1.4); $('#moon').hidden=true; draw()};
$('#minus').onclick=()=>{
  zoom=Math.max(1,zoom/1.4);
  if (zoom<1.001) {
    reset();
    $('#moon').hidden=+floor.value!==0;
  }
  draw();
};
$('#reset').onclick=reset;
let drag;
canvas.onpointerdown=e=>{
  canvas.setPointerCapture(e.pointerId);
  drag={x:e.clientX,y:e.clientY,dx,dy};
};
canvas.onpointermove=e=>{
  if (!drag || zoom===1) return;
  dx=drag.dx+e.clientX-drag.x;
  dy=drag.dy+e.clientY-drag.y;
  draw();
};
canvas.onpointercancel=()=>drag=null;
canvas.onpointerup=e=>{
  const old=drag;
  drag=null;
  if (!old || !transform || Math.hypot(old.x-e.clientX,old.y-e.clientY)>5) return;
  const label=mapLabels.find(l=>Math.abs(l.x-e.offsetX)<l.width/2 && Math.abs(l.y-e.offsetY)<12);
  if (label) {
    target.value=label.name;
    target=target===start ? end : start;
    clearRoute();
    return;
  }
  const {left,top,scale}=transform;
  let nearest, best=36;
  nodes.forEach((n,i)=>{
    if (i===moon || n.layer!==+floor.value) return;
    const d=Math.hypot(n.x*scale+left-e.offsetX,n.y*scale+top-e.offsetY);
    if (d<best) {best=d;nearest=i}
  });
  if (nearest===undefined) return;
  target.value=places.find(p=>p[2]===nearest && names.get(p[1])?.size===1)?.[1] || nodes[nearest].id;
  target=target===start ? end : start;
  clearRoute();
};
function add(tag,text,parent=result) {
  const el=document.createElement(tag);
  el.textContent=text;
  parent.append(el);
  return el;
}
function clearRoute() {
  path=[];
  result.replaceChildren();
  add('small','常用终点');
  for (const name of ['食堂','图书馆','汲学楼','北门']) {
    add('button',name).onclick=()=>{end.value=name; $('form').requestSubmit()};
  }
  draw();
}
clearRoute();
for (const input of [start,end]) input.onfocus=()=>target=input;
$('form').oninput=clearRoute;
$('#swap').onclick=()=>{
  const replan = path.length > 0;
  [start.value,end.value]=[end.value,start.value];
  if (replan) $('form').requestSubmit();
  else clearRoute();
};
$('#sun').onchange=()=>{
  if ($('#sun').checked && !end.value) end.value=places.find(p=>p[2]===sunset)[0];
};
$('#moon').onclick=()=>{end.value='月球';clearRoute();reset()};
$('form').onsubmit=e=>{
  e.preventDefault();
  clearRoute();
  result.replaceChildren();
  const from=resolve(start.value), to=resolve(end.value);
  if (!from || !to) {
    result.textContent='未找到'+(!from?'起点':'终点')+'，请从地点列表中选择。';
    return;
  }
  const plan=route(from,to,+$('input[name=mode]:checked').value);
  if (!plan) {result.textContent='两地之间暂无可用路线。';return}
  path=plan.path;
  const lunar=path.includes(moon);
  show(lunar?0:nodes[path[0]].layer);
  const summary=lunar ? (plan.distance/1000).toLocaleString('zh-CN')+' 公里 · 约 '+(plan.time/31557600).toFixed(1)+' 年'
    : Math.round(plan.distance)+' 米 · '+Math.floor(plan.time/60)+' 分 '+Math.floor(plan.time%60)+' 秒';
  add('h2',summary);
  if (lunar) {
    $('#trip').textContent=summary;
    const reveal=()=>$('dialog').showModal();
    add('button','☾ 校园之外').onclick=reveal;
    if (to.has(moon)) {
      try {
        if (!localStorage.moonAward) {reveal(); localStorage.moonAward='1'}
      } catch {reveal()}
    }
  } else if ($('#sun').checked && !nodes[path.at(-1)].layer) add('p',sunsetPlan(plan.time));
  for (const layer of new Set(path.map(id=>nodes[id].layer)))
    add('button',layers[layer][0]).onclick=()=>show(layer);
  const list=add('ol','');
  for (const {name,d} of plan.steps)
    add('li',name+(d && !lunar?' · '+Math.round(d)+' 米':''),list);
  const panel = $('aside');
  panel.scrollTop = Math.max(0, result.offsetTop - panel.offsetTop + 108 - panel.clientHeight);
};
