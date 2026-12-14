"""Build a standalone offline viewer for the SQLite cross-reference."""
import argparse
import base64
import gzip
import json
import sqlite3
from pathlib import Path

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('database', type=Path)
parser.add_argument('output', type=Path)
args=parser.parse_args()
db=sqlite3.connect(args.database.resolve().as_uri()+'?mode=ro',uri=True)
db.row_factory=sqlite3.Row
d={k:[dict(r) for r in db.execute('select * from '+k)] for k in ['move_locks','arenas','doors','parts','costume_locks','costumes','moves','roster','persona_outfits','other_names','identity_leads','unlisted_clips','mayhem_comparison','move_inventory','roster_audit','payload_groups']}
if db.execute("SELECT 1 FROM sqlite_master WHERE name='media_index'").fetchone():
 d['media_index']=[dict(r) for r in db.execute('select * from media_index')]
if db.execute("SELECT 1 FROM sqlite_master WHERE name='caw_files'").fetchone():
 d['caw_files']=[dict(r) for r in db.execute('select texture,candidate_selectors,identical_layers from caw_files')]
for k in ('arena_objects','arena_rooms','arena_placements','arena_bse_models','weapon_objects',
          'weapon_placements','weapon_animation_dispatch','door_placements','weapon_name_evidence','doorways'):
 if db.execute('SELECT 1 FROM sqlite_master WHERE name=?',(k,)).fetchone():
  d[k]=[dict(r) for r in db.execute('SELECT * FROM '+k)]
d['usage']=[list(r) for r in db.execute('select group_id,menu_index,roster_index*4+slot from preset_links')]
for k,sql in {
 'assigned':'select roster_index,move_id,group_concat(field),ordinal from assigned_moves group by roster_index,move_id,ordinal',
 'clips':'select archive,ordinal,move_id,native_format from cat_records',
 'layers':'select roster_index*4+slot,texture from texture_layers order by roster_index,slot,ordinal',
 'partners':'select move_id,linked_id from move_links order by move_id,field_offset'
}.items():
 if k=='layers' and not db.execute("SELECT 1 FROM sqlite_master WHERE name='texture_layers'").fetchone():
  d[k]=[]
 else:
  d[k]=[list(r) for r in db.execute(sql)]
html="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'">
<title>WCW Backstage Assault | Roster &amp; unlock database</title>
<style>
*{box-sizing:border-box}body{background:#f2f3f6;color:#192339;margin:0;font:15px system-ui}header{background:#101d31;color:white;border-top:5px solid #ffd24b;padding:23px 4vw}h1{font-size:clamp(23px,3vw,35px);margin:6px 0 12px;letter-spacing:-1px}small{font:700 12px monospace;letter-spacing:1.5px;color:#ffd24b}main{margin:24px 4vw}button,input,select,.file{font:inherit;border:1px solid #bcc7d4;border-radius:6px;padding:9px 12px;color:inherit;background:white;cursor:pointer}button:hover,.file:hover{border-color:#1c73bb}nav,.line{display:flex;align-items:center;flex-wrap:wrap;gap:7px}nav button[aria-pressed=true],.file{background:#ffd24b;border-color:#ffd24b;color:#101d31;font-weight:650}#clear{background:transparent;color:white;padding:5px 10px}#save{font-size:13px;color:#cedbee;margin-left:5px}p{max-width:95ch;line-height:1.5}#search{flex:1;min-width:200px;cursor:text}.grid{overflow:auto;max-height:58vh;border:1px solid #d1d9e1;border-radius:8px;background:white;margin:14px 0}table{border-collapse:collapse;width:100%;font-size:14px}thead{position:sticky;top:0;background:#243751;color:white}td,th{text-align:left;padding:11px 15px;white-space:nowrap;border-bottom:1px solid #e4e9f0}th{font-size:12px;letter-spacing:.4px}td.wrap{white-space:normal;min-width:300px;max-width:480px}tr:nth-child(even){background:#f6f8fa}tbody tr:hover{background:#fff7d8}.locked{color:#922e2d;font-weight:bold}.open{color:#006653;font-weight:bold}footer{font-size:13px;color:#475574}#count{font-weight:650}#browse{position:absolute;opacity:0;width:1px;height:1px}.file:focus-within{outline:3px solid white}button[hidden],select[hidden]{display:none}
</style>
<header><small>WCW BACKSTAGE ASSAULT &nbsp; / &nbsp; PS1 USA &nbsp; / &nbsp; SLUS-01274</small><h1>Roster &amp; unlock database</h1>
<div class="line"><label class="file">Inspect .sav<input type="file" accept=".sav" id="browse"></label><button id="clear" hidden>Remove</button><span id="save">Optional · 16 KiB extracted WCW save · read-only and offline</span></div></header>
<main><nav></nav><p id="help"></p><div class="line"><input type="search" id="search" aria-label="Search current list" placeholder="Search names, IDs or offsets"><select id="cat" aria-label="Part category"></select><select id="state" aria-label="Filter save flags"><option>All flags</option><option>Locked</option><option>Unlocked</option></select><span id="count"></span></div>
<div class="grid"><table><thead></thead><tbody></tbody></table></div>
<footer>Offsets refer to the extracted save. Slots start at 0. A set lock bit means locked. A dash means no mapping in this table. Runtime addresses are separate from save offsets. The viewer never writes to your save.</footer></main>
<script>
const data=DATAHERE, $=x=>document.querySelector(x);
const tabs={roster:'Roster',persona_outfits:'Personas & templates',other_names:'Other names',identity_leads:'Wrestler leads',mayhem_comparison:'Mayhem comparison',move_inventory:'Move usage',roster_audit:'Roster checks',payload_groups:'Clip matches',...(data.media_index?{media_index:'Portraits & test assets'}:{}),...(data.caw_files?{caw_files:'CAW textures'}:{}),unlisted_clips:'Unlisted clips',assigned_moves:'Movesets',animations:'Animation records',move_locks:'Move locks',arenas:'Arenas',doors:'Door sides',...(data.doorways?{doorways:'Physical doorways'}:{}),...(data.arena_objects?{weapon_objects:'Weapon objects',weapon_placements:'Weapon locations',weapon_animation_dispatch:'Weapon animations',weapon_name_evidence:'Weapon clues',arena_rooms:'Rooms',arena_objects:'All object definitions',arena_placements:'Room placements',door_placements:'Door locations'}:{}),...(data.arena_bse_models?{arena_bse_models:'BSE models'}:{}),parts:'CAW parts',costume_locks:'Costume locks',costumes:'All costumes',moves:'All move records'};
const tips={
weapon_objects:'60 interactive definitions have a nonzero held-object animation class. 52 are placed in the shipped rooms. Family is an animation style, not the object name; alternate or breakable states can share a model or identity. No independent weapon unlock bit is established.',
weapon_placements:'99 placed interactive records use a Bat, Chair or Box animation class. Position values are raw game units. BSE ordinals list matching model IDs, not a one-to-one instance allocation.',
weapon_animation_dispatch:'Direct GAME.OVR lookup rows: four classes per action, with ordinary movement for class 0. Chair wall pickup shares Box move 127.',
weapon_name_evidence:'Names and environmental clues confirmed in original PS1 front-end strings. Object IDs and save offsets deliberately remain blank until traced.',
arena_rooms:'14 room descriptors across seven arenas. GAME arena IDs and menu/save arena IDs differ for Loading Bay and Locker Rooms. Room indices are zero-based; room labels are not inferred.',
arena_objects:'All 170 gameplay object definitions, including scenery, alternate states and definitions without a static placement. Raw fields remain uninterpreted unless traced.',
arena_placements:'306 original 14-byte placement entries. Positions and raw fields are signed stored units. Not all are weapons. Direct BSE matches are by model ID.',
door_placements:'30 placed door sides with exact source and destination rooms, spawn coordinates and verified partner IDs. Linked door ID is the original raw table, not the inferred pair.',
doorways:'15 physical doorway connections: 8 between arenas and 7 within arenas. Each pair has unique reverse room routes and matching nearest spawn coordinates in both directions. Raw link discrepancies are preserved.',
arena_bse_models:'363 model directory entries; repeated IDs and one-based references are retained. Span is through the next entry, not necessarily the used mesh length.',

payload_groups:'One row per SHA-256 of nonempty payload bytes. Locations show archive, zero-based ordinal and move ID. Search by motion code, move name, archive or digest.',
caw_files:'CAW_PSX.BIG inventory. Selector names are inferred. Costume matches use identical SHA-256 of stored bytes when COSTUMES.BIG is supplied. A blank match does not prove a file is unused.',
persona_outfits:'One row per outfit. Search either roster name, persona, model, part, texture or move. Slots start at zero. Moves belong to the parent roster record. Character and costume flags are separate.',
other_names:'FLUFF.OVR nickname pointers, resource keys and default scores. Byte 26 is compared numerically with roster IDs. A match does not establish an alias.',
identity_leads:'Existing identity links the person to a roster row. Associations with individual clues are hypotheses. First ASCII hits include aliases of at least three characters and can be incidental. See README for sources.',
mayhem_comparison:'Published Mayhem list with separate Sting variants. Hidden applies to Mayhem only. Search No roster match for unresolved names. Historical aliases do not establish an extra selectable outfit.',
move_inventory:'Search No direct default assignment for moves outside the 155 preset fields. Referenced by lists incoming move links. A clip can be a reaction or shared action. No menu access is implied.',
roster_audit:'Static checks on the supplied archives. Passing these checks does not test character selection or gameplay.',
media_index:'Numeric portrait tags and pinup filenames match internal IDs. Unassigned graphics have no numeric link. A test filename alone cannot establish whether the game loads it.',
unlisted_clips:'CAT IDs beyond the move table. Matches compare all payload bytes after the ID and length. A duplicate need not share a menu assignment.',
roster:'Search a wrestler, move, costume, texture or CAT filename. Save state shows the character bit only. Portrait ordinals use SHPP labels. XA filenames match numerically and remain unverified. A shared preset means identical default assignments.',assigned_moves:'One row per wrestler and distinct assigned move. Fields 0–153 come from the main list. Field 154 is the separate move at +0x1EE. Linked IDs may include reactions. Unique means only one preset uses this move.',animations:'All CAT records, including duplicate IDs and unsupported entries. Search an archive, move name or ID. A format number indicates a native clip header, without guaranteeing playback.',move_locks:'The game checks 11 move IDs, including one taunt. The award routine at 0x800E1A68 scans the bits in order and clears the first set bit. Exact gameplay prerequisites remain unverified.',arenas:'Save status uses the permanent exhibition byte. Alternate mode uses 0x42B. A set progress bit at 0x3BA records progress. Reward masks follow the three rows in the game code.',doors:'16 cross-arena sides test the destination arena mask; 14 same-arena sides do not use a destination arena bit. All 30 have paired_door_id; linked_id retains the original raw value. Seven raw links disagree with the resolved doorway partners. One zero row is unclassified. No independent door save flags are confirmed.',parts:'Search by wrestler, costume or part. Preset use does not establish an unlock requirement. The list includes placeholders, NONE and length controls. Search “No preset selection” for entries absent from default outfits. File candidates use family and hex index. Identical layers match stored bytes. Independent part flags remain unverified.',costume_locks:'19 costumes share 12 bits. The internal ID selects the lock bit. The roster index selects the costume archive. Two costumes on the same bit unlock together.',costumes:'All 64 roster entries and their four presets. A blank flag means that the costume is absent from the costume lock table.',moves:'All 557 records from wrestler.pch, including base actions, partner animations and the no-move entry. These are not all selectable moves.'};
for(const g of data.payload_groups)g.moves=g.move_ids.split(' | ').map(id=>data.moves[id]?[id,data.moves[id].name,data.moves[id].animation].join(' '):id+' unlisted').join(' · ');
const historyByRow={}, leadParts={}, leadMoves={};
for(const h of data.identity_leads){
 if(h.roster_index!==null)(historyByRow[h.roster_index]??=new Set()).add([h.search_name,h.aliases].filter(Boolean).join(' / '));
 if(h.move_id!==null)(leadMoves[h.move_id]??=[]).push(h.search_name);
 if(h.group_id!==null)(leadParts[h.group_id+'_'+h.menu_index]??=[]).push(h.search_name);
}
for(const m of [...data.move_inventory,...data.moves,...data.move_locks])m.research_leads=(leadMoves[m.move_id]||[]).join(' · ');
for(const p of data.parts)p.research_leads=(leadParts[p.group_id+'_'+p.menu_index]||[]).join(' · ');
const historyNames=id=>[...(historyByRow[id]||[])].join(' · ');
for(const r of data.mayhem_comparison)r.clues=data.identity_leads.filter(h=>h.search_name===r.research_name&&h.clue).map(h=>h.clue).join(' · ');
const aliases=data.persona_outfits.map(i=>[i.short_name,i.persona,i.code].join(' / '));
const names=data.roster.map(r=>[...new Set(aliases.slice(4*r.roster_index,4*r.roster_index+4)),historyNames(r.roster_index)].join(' · '));
const links={};for(const [g,i,n] of data.usage){let c=data.costumes[n];(links[g+'_'+i]??=[]).push(c.wrestler+' / '+c.costume+' / '+aliases[n])}
for(let p of data.parts){delete p.wrestlers;p.presets=(links[p.group_id+'_'+p.menu_index]||[]).join(' · ')}
const refs={}, users={}, partNames={}, outfitParts={}, files={};
for(const p of data.parts)partNames[p.group_id+'_'+p.menu_index]=p.category+' / '+p.part;
for(const [g,i,n] of data.usage)(outfitParts[n]??=[]).push(partNames[g+'_'+i]);
for(const [n,texture] of data.layers)(files[n]??=[]).push(texture);
for(const [a,b] of data.partners)(refs[a]??=[]).push(b+' '+data.moves[b].name);
for(const [w,id] of data.assigned)(users[id]??=[]).push(w);
data.assigned_moves=data.assigned.map(([w,id,fields,entry])=>{
 let r=data.roster[w],m=data.moves[id];
 return {wrestler:r.wrestler,aliases:names[w],move_id:id,name:m.name,animation:m.animation,archive:r.archive,entry,fields,usage:users[id].length===1?'Unique':'Shared',linked:(refs[id]||[]).join(' · '),other_users:users[id].filter(i=>i!==w).map(i=>data.roster[i].wrestler).join(' · ')}
});
data.animations=data.clips.map(([archive,entry,move_id,format])=>({archive,entry,move_id,name:data.moves[move_id]?.name,animation:data.moves[move_id]?.animation,format}));
for(const c of data.costumes){
 const n=c.roster_index*4+c.slot;c.aliases=aliases[n];c.textures=(files[n]||[]).join(' · ');c.parts=(outfitParts[n]||[]).join(' · ');
}
for(const r of data.roster){
 const outfits=data.costumes.filter(c=>c.roster_index===r.roster_index), moves=data.assigned_moves.filter(m=>m.wrestler===r.wrestler);
 r.aliases=names[r.roster_index];
 r.costumes=outfits.map(c=>c.costume+' / '+c.archive+' / '+c.body+' / '+c.hair+' / '+c.palette).join(' · ');
 r.moves=moves.map(m=>m.move_id+' '+m.name+' ('+m.animation+')').join(' · ');
 r.textures=[...new Set(outfits.flatMap(c=>c.textures.split(' · ')))].join(' · ');
 r.parts=[...new Set(outfits.flatMap(c=>c.parts.split(' · ')))].join(' · ');
}
for(const i of data.persona_outfits){
 const c=data.costumes[i.roster_index*4+i.slot];
 i.historical_names=data.mayhem_comparison.filter(r=>r.roster_index===i.roster_index&&r.mayhem_name!=='Wolfpac Sting'&&r.mayhem_name!=='Hollywood Hulk Hogan').map(r=>r.mayhem_name).join(' · ');i.parts=c.parts;i.textures=c.textures;i.moves=data.roster[i.roster_index].moves;
}
for(const c of data.costume_locks)c.aliases=aliases[c.roster_index*4+c.slot];
for(const m of data.media_index||[])m.aliases=data.roster.find(r=>r.internal_id===m.internal_id)?.aliases||'';
const layerOwners={};
for(const [n,texture] of data.layers)(layerOwners[texture]??=new Set()).add(data.costumes[n].wrestler+' / '+data.costumes[n].costume+' / '+aliases[n]);
for(const t of data.caw_files||[])t.presets=[...new Set(t.identical_layers.split(' | ').flatMap(k=>[...(layerOwners[k]||[])]))].join(' · ');
let key='roster',save=null;
const states=r=>!save||!r.mask?'—':(save[Number(r.save_offset)]&Number(r.mask))?'Locked':'Unlocked';
for(const [k,title] of Object.entries(tabs)){let b=document.createElement('button');b.textContent=title;b.onclick=()=>{key=k;$('#search').value='';$('#cat').value='';$('#state').selectedIndex=0;render()};b.dataset.key=k;$('nav').append(b)}
$('#cat').add(new Option('All categories',''));for(const name of new Set(data.parts.map(r=>r.category)))$('#cat').add(new Option(name,name));
function render(){
 document.querySelectorAll('nav button').forEach(b=>b.setAttribute('aria-pressed',b.dataset.key===key));
 $('#help').textContent=tips[key];let rows=data[key],cols=Object.keys(rows[0]),flags=!!save&&cols.includes('save_offset');
 $('#state').hidden=!flags;$('#cat').hidden=key!=='parts';
 if(flags)cols.unshift('save_state');
 let q=$('#search').value.toLowerCase().trim().split(/\\s+/),list=rows.filter(r=>{
 if(key==='parts'&&$('#cat').value&&r.category!==$('#cat').value)return false;
 if(flags&&$('#state').selectedIndex&&states(r)!==$('#state').value)return false;
 let line=Object.values(r).join(' ').toLowerCase();return q.every(t=>line.includes(t))});
 $('#count').textContent=list.length+' / '+rows.length;
 $('thead').replaceChildren();$('tbody').replaceChildren();let h=$('thead').insertRow();
 for(let c of cols){let th=document.createElement('th');th.textContent=c.replaceAll('_',' ').toUpperCase();h.append(th)}
 for(const r of list){let tr=$('tbody').insertRow();for(let c of cols){let td=tr.insertCell(),v=c==='save_state'?states(r):r[c];td.textContent=v==null||v===''?'—':v;
 if(c==='save_state')td.className=v==='Locked'?'locked':v==='Unlocked'?'open':'';
 if(['locations','historical_names','first_ascii_hits','roster_archives','other_archives','aliases','clips','presets','moves','costumes','textures','parts','other_users','linked','default_users'].includes(c)&&v){td.className='wrap';let d=document.createElement('details'),s=document.createElement('summary');s.textContent='Show '+c.replaceAll('_',' ');d.append(s,document.createTextNode(v));td.replaceChildren(d)}}}
 $('.grid').scrollTop=0;$('.grid').scrollLeft=0;
}
for(let k of ['search','cat','state'])$('#'+k).oninput=render;
function reset(msg){save=null;$('#browse').value='';$('#save').textContent=msg;$('#clear').hidden=true;$('#state').selectedIndex=0;render()}
$('#clear').onclick=()=>reset('No save loaded');
$('#browse').onchange=async e=>{const file=e.target.files[0];if(!file)return;
try{if(file.size!==16384)throw Error();let b=new Uint8Array(await file.arrayBuffer());if(b[0]!==83||b[1]!==67)throw Error();
if(e.target.files[0]!==file)return;save=b;$('#save').textContent=file.name+' · raw flags only · game identity and CRC unchecked';$('#clear').hidden=false;render()}
catch{reset('Expected a 16 KiB extracted PS1 save with an SC header.')}};
render()
</script></html>"""

payload=base64.b64encode(gzip.compress(json.dumps(d,separators=(',',':')).encode(),mtime=0)).decode()
html=html.replace('<script>','<script>\n(async()=>{').replace('DATAHERE', '''await new Response(new Blob([Uint8Array.from(atob(PAYLOAD),c=>c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream('gzip'))).json()'''.replace('PAYLOAD',json.dumps(payload))).replace('</script>', '''})().catch(()=>document.querySelector('#help').textContent='Open in a modern browser with gzip support.')
</script>''')
args.output.write_text(html,encoding='utf-8')
