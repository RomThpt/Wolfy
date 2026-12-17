#pragma once

namespace wolfy {

// Sent directly from flash after the per-session theme and token.
inline constexpr char linkPage[] = R"HTML(
<title>Wolfy Link</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:1rem/1.5 system-ui,sans-serif}
main{width:min(27rem,90vw);margin:auto;padding:clamp(1.25rem,6svh,4rem) 0}
header,section,button{display:flex;align-items:center;gap:.7rem}
header{font-weight:750;font-size:1.25rem;letter-spacing:-.04em}
header svg{color:var(--accent);width:2.1rem}
#live{margin-left:auto;color:var(--muted);font:600 .85rem system-ui;letter-spacing:0}
#live:before{content:"";display:inline-block;width:.55rem;height:.55rem;border-radius:50%;
background:currentColor;margin-right:.45rem}
#live.online{color:var(--accent)}
article{text-align:center;background:var(--panel);border-radius:1.7rem;
padding:clamp(1.4rem,5svh,2.4rem) 1.2rem 1.2rem;margin:1.6rem 0 1.1rem}
h1{font-size:.875rem;letter-spacing:.14em;text-transform:uppercase;margin:0;color:var(--muted)}
.gauge{display:grid;place-items:center;position:relative;width:min(59vw,33svh,15rem);
aspect-ratio:1;margin:1.4rem auto 1.6rem}
.gauge svg{position:absolute;width:100%;height:100%;transform:rotate(-90deg);color:var(--accent)}
strong{font-size:clamp(2rem,min(13vw,7.5svh),3.7rem);font-weight:680;letter-spacing:-.065em}
button{width:100%;justify-content:center;border:0;border-radius:1rem;background:var(--accent);
color:var(--bg);font:bold 1.1rem system-ui;padding:1rem;cursor:pointer}
button:disabled{opacity:.55;cursor:default}
button:focus-visible{outline:3px solid var(--text);outline-offset:3px}
output{display:block;font-size:.92rem;margin-top:1rem}
section{font-size:.875rem;color:var(--muted);align-items:flex-start;padding:0 .5rem}
section svg{flex:none;margin-top:.18rem}
@media(max-height:600px){
  main{padding:.75rem 0}article{padding:1rem;margin:.75rem 0}
  .gauge{margin:.75rem auto}output{margin-top:.6rem}
}
</style>
<main>
<header>
<svg viewBox="0 0 32 32" aria-hidden="true">
<path fill="currentColor" d="M1 1l10 6h10L31 1l-2 12 2 6-7 1-8 11-8-11-7-1 2-6z"/>
<path fill="var(--bg)" d="M6 12l7 3v2l-5-1zm20 0-7 3v2l5-1zM13 22h6l-3 4z"/>
</svg>Wolfy Link<span id="live" role="status">Connecting</span>
</header>
<article>
<h1>Nesso N1 battery</h1>
<div class="gauge">
<svg viewBox="0 0 120 120" stroke="currentColor" fill="none" stroke-width="7" aria-hidden="true">
<circle cx="60" cy="60" r="55" opacity=".14"/>
<circle id="charge" cx="60" cy="60" r="55" pathLength="100" stroke-dasharray="0 100" stroke-linecap="round"/>
</svg>
<strong id="level">–</strong>
</div>
<button id="find" disabled>
<svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
<circle cx="12" cy="12" r="8"/><circle cx="12" cy="12" r="2"/><path d="M12 0v5m0 14v5M0 12h5m14 0h5"/>
</svg>Find Wolfy</button>
<output id="result">Shows a message and chirps if sound is on.</output>
</article>
<section>
<svg width="19" height="19" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
<rect x="5" y="10" width="14" height="11" rx="2"/><path d="M8 10V7a4 4 0 0 1 8 0v3"/></svg>
<span>Local Wi-Fi only. Sharing ends when the display sleeps or after two minutes.</span>
</section>
</main>
<script>
const byId=id=>document.getElementById(id);
const find=byId('find'),live=byId('live'),result=byId('result');
const headers={'X-Wolfy-Link':document.querySelector('meta[name=wolfy]').content};
let online=false,busy=false;
async function request(path,method){
  const control=new AbortController();
  const timeout=setTimeout(()=>control.abort(),2500);
  try{
    const response=await fetch(path,{method,headers,cache:'no-store',signal:control.signal});
    if(!response.ok)throw Error();
    return await response.json();
  }finally{clearTimeout(timeout)}
}
async function refresh(){
  try{
    const data=await request('/status','GET');
    if(!Number.isInteger(data.battery)||data.battery<0||data.battery>100)throw Error();
    byId('level').textContent=data.battery+'%';
    byId('charge').setAttribute('stroke-dasharray',data.battery+' 100');
    if(!online)result.textContent='Shows a message and chirps if sound is on.';
    online=true;
  }catch{
    online=false;
    byId('level').textContent='–';
    byId('charge').setAttribute('stroke-dasharray','0 100');
    result.textContent='Check Nearby on Wolfy and reload this page.';
  }
  live.textContent=online?'Connected':'Offline';
  live.className=online?'online':'';
  find.disabled=!online||busy;
  setTimeout(refresh,2000);
}
find.onclick=async()=>{
  if(busy||!online)return;
  busy=find.disabled=true;
  result.textContent='Sending…';
  try{
    await request('/find','POST');
    if(online)result.textContent='Request sent. Check the Wolfy display.';
  }catch{
    if(online)result.textContent='Request unconfirmed. Check Wolfy.';
  }
  setTimeout(()=>{busy=false;find.disabled=!online},2000);
};
refresh();
</script></html>)HTML";

} // namespace wolfy
