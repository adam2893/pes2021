// Render approved public data only; no HTML interpolation.
(() => {
"use strict";
const $=id=>document.getElementById(id);
function el(tag,cls,text,...children){const e=document.createElement(tag);if(cls)e.className=cls;if(text!=null)e.textContent=text;e.append(...children);return e;}
const n=x=>x==null?"Unavailable":Number(x).toLocaleString("en-US");
const title=(s,t)=>s.append(el("h2",null,t));
const tile=(v,l)=>el("div","tile",null,el("strong",null,v),el("small",null,l));
function render(d){
const c=d.counts||{},v=d.verification||{},h=d.headline||{},events=[...(d.timeline||[])].reverse();
$("freshness").textContent=d.updated||"Update date unavailable";
const overview=$("overview");
const focus=d.focus||(h.note||"").match(/Current focus: (.*?)\./)?.[1]||"See latest development";
overview.append(el("div","hero",null,el("div","eyebrow","Current development"),el("h1",null,"PES 2021 reconstruction"),el("h3",null,focus),el("p","muted","Rebuilding the original game's systems in portable native code. Not yet a playable replacement.")));
overview.append(el("div","grid",null,tile(n(c.named_addresses),"Named addresses"),tile(n(c.port_rows_total),"Port records"),tile(v.verified_tests==null?"Unavailable":v.verified_tests+"/"+v.verified_tests,"Verified baseline tests"),tile(v.baseline||"Unavailable","Regression baseline"),tile(n(c.tests),"Registered tests"),tile(n(c.ps4_named_function_records),"PS4 seed records")));
const fidelity=c.port_rows_by_fidelity||{},total=Object.values(fidelity).reduce((a,b)=>a+Number(b),0);
const panel=el("div","panel",null,el("h3",null,"Implementation fidelity"),el("p","muted","Classification of recorded ports, not percentage of the game reconstructed."));
const bar=el("div","stack");bar.setAttribute("aria-label","Port fidelity distribution");
for(const [key,value] of Object.entries(fidelity)){const seg=el("span");seg.style.width=(total?value/total*100:0)+"%";seg.title=key+": "+value;bar.append(seg);}
panel.append(bar,el("p",null,Object.entries(fidelity).map(([k,x])=>n(x)+" "+k).join(" · ")||"Unavailable"));overview.append(panel);
const recent=el("div","panel",null,el("h3",null,"Latest integrations"));events.slice(0,3).forEach(t=>recent.append(el("p",null,t.date+" — "+t.title)));overview.append(recent);
const road=$("roadmap");title(road,"Project roadmap");
const stages=d.roadmap||[
["S1a","Career creation","complete","Complete for tested scope"],
["S1b","Master League simulation","active","Daily simulation and transfer negotiation"],
["S1c","Compatibility and cleanup","pending","Remaining shortcuts and compatibility"],
["S1d","News and narrative","mixed","Partial implementation"],
["S1e","Management lifecycle","pending","Club and national management"],
["S2","Architecture and integration","pending","Integration and architecture review"],
["UI","Original interface","mixed","Early resource and rendering work"],
["ME","Match engine","pending","Future reconstruction"]];
for(const [id,name,status,desc] of stages){const detail=el("details",null,null,el("summary",null,id+" · "+name+" — "+status),el("p",null,desc));road.append(detail);}
road.append(el("p","muted","Roadmap status is editorial, not a measured completion percentage. Review: "+(d.editorial_as_of||"unavailable")));
for(const group of d.left||[]){const ul=el("ul");group.items.forEach(i=>ul.append(el("li",null,i)));road.append(el("div","panel",null,el("h3",null,group.group),ul));}
const ml=$("master-league");title(ml,"Master League systems");
ml.append(el("p","muted","Expand a subsystem to see its scope and limitations. Exact refers to tested scope, not universal equivalence."));
const field=(label,v)=>v?[el("p",null,null,el("strong",null,label+": "),v)]:[];
for(const a of d.areas||[]){ml.append(el("details",null,null,el("summary","line",null,el("span",null,a.name),el("span","tag "+a.status,a.status)),el("p",null,a.text),...field("Implemented",a.implemented),...field("Supported by reading the executable",a.static),...field("Confirmed in recorded game runs",a.runtime),...field("Outstanding uncertainties",a.uncertainties),...field("Blocked",a.blocked),...field("Next",a.next)));}
const verify=$("verification");title(verify,"Verification");
verify.append(el("div","panel",null,el("h3",null,"Baseline evidence"),el("p",null,(v.baseline||"Unavailable")+" · "+(v.verified_as_of||"Date unavailable")),el("p","muted","Baseline pass count is distinct from registered tests and later integration runs. Regression equivalence is not original-game equivalence.")));
verify.append(el("h3",null,"Recorded checks"),el("p","muted","Historical reference comparisons and simulation runs; not a current test suite."));
const checks=el("div","grid");for(const item of d.checks?.items||[])checks.append(tile(item.value,item.label));verify.append(checks);
const hist=el("details",null,null,el("summary",null,"Historical executable comparison metrics"));for(const m of Object.values(d.match_metrics||{}))hist.append(el("p",null,m.as_of+" · "+m.matched+"/"+m.total+" — "+m.label+". "+m.scope));verify.append(hist);
const log=$("changelog");title(log,"Development history");const search=el("input");search.type="search";search.placeholder="Filter development history";search.setAttribute("aria-label","Filter development history");const list=el("div");log.append(search,list);
function filter(){const q=search.value.toLowerCase();list.replaceChildren();for(const t of events.filter(t=>(t.date+" "+t.title+" "+t.text).toLowerCase().includes(q)))list.append(el("article","event",null,el("time",null,t.date),el("h3",null,t.title),el("p",null,t.text)));}search.addEventListener("input",filter);filter();
$("footer").textContent="Generated "+(d.updated||"unknown")+" · Source "+(d.source_commit||"unknown")+" · Editorial review "+(d.editorial_as_of||"unknown");
}
function fail(){const e=$("error");e.hidden=false;e.textContent="Unable to load dashboard data.";}
if(location.protocol==="file:"){try{render(JSON.parse($("summary-data").textContent));}catch(e){fail();}}else{fetch("summary.json",{cache:"no-cache"}).then(r=>{if(!r.ok)throw Error(r.status);return r.json();}).then(render).catch(fail);}
})();
