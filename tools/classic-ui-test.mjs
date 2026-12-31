// Disposable lab only. Start after pressing Start Server with Server Status in front.
import {crc32,inflateSync} from 'node:zlib';
import {execFile} from 'node:child_process';
import {promisify} from 'node:util';
import {appVersion,checkCatalog,headerCRC} from './classic-release.mjs';
import {readFileSync} from 'node:fs';
import {connect} from './classic-client.mjs';
import {labProfile} from './classic-profile.mjs';
import {setTimeout as pause} from 'node:timers/promises';
import assert from 'node:assert/strict';
const exchanges=[];
const {client,close}=await connect(labProfile(),'127.0.0.1',true,undefined,
  record=>exchanges.push(record));
const successes=new Set();
const call=async (name,args={},error=false)=>{
  const r=await client.callTool({name,arguments:args});
  assert.equal(!!r.isError,error,name);
  if(!error)successes.add(name);
  return r.structuredContent??(r.content[0].text??r.content[0]);
};
try{
  const {tools}=await client.listTools();
  checkCatalog(tools);
  const status='Sprout', history='Request Log';
  const controls=async title=>{
    const page=await call('get_window_controls',{owner:'Sprout',title});
    assert.ok(page.matched && page.title===title);
    assert.ok(page.bounds.right<=640 && page.bounds.bottom<=480);
    return page.controls;
  };
  const click=async (buttons,label)=>{
    const b=buttons.find(c=>c.type==='button' && c.label===label && c.visible && c.enabled);
    assert.ok(b,'Missing button '+label);
    const {left,top,right,bottom}=b.bounds;
    await call('click',{x:(left+right)>>1,y:(top+bottom)>>1});
    await pause(360);
  };
  const verifyMenus=async()=>{
    const menus=(await call('list_menus')).trim().split(/\r?\n/);
    assert.deepEqual(menus.slice(0,4),['Apple','File','Edit','Window']);
    assert.ok(menus.includes('Help'));
    assert.match(await call('get_menu_items',{menu:'Apple'}),/^About Sprout/);
  };
  await verifyMenus();
  let buttons=await controls(status);
  assert.ok(buttons.some(b=>b.label==='Stop Server'));
  assert.ok(!buttons.some(b=>b.label==='Copy URL' || b.label?.startsWith('Preferences') || b.type==='editText'));
  assert.equal(buttons.filter(b=>b.type==='button').length,2);
  assert.match(await call('get_menu_items',{menu:'Edit'}),/Preferences/);
  if(buttons.some(b=>b.label==='Hide Log'))await click(buttons,'Hide Log');
  assert.ok(!(await call('list_windows')).includes(history));
  assert.equal(await call('ping'),'pong');
  if(process.argv.includes('--workflow'))await queuedActivation();
  const mark=exchanges.length;
  await click(await controls(status),'Show Log');
  await controls(status);
  const observed=exchanges.slice(mark);
  assert.deepEqual(observed.map(r=>r.tool),['get_window_controls','click','get_window_controls']);
  assert.equal(observed[1].connection,'close');
  assert.equal(observed[2].reused,false);
  assert.ok((await call('list_windows')).includes(history));
  console.log('PASS exactly one click, fresh connection for controls, resulting log visible');
  assert.ok((await controls(status)).some(b=>b.label==='Hide Log'));
  console.log('PASS compact status, Hide / Show Log and serving with the log closed');
  const heap=s=>Number(s.match(/free heap (\d+) KiB/)[1]);
  const before=await call('get_status');
  assert.ok(before.includes('Front: Sprout'));
  for(let i=0;i<144;i++)assert.equal(await call('ping'),'pong');
  const after=await call('get_status');
  console.log('PASS 144 pings across connection renewals, reported heap KiB',heap(before),'->',heap(after));
  assert.match(after,/Screen \d+x\d+ at/);
  const secret='Disposable-clipboard-fixture';
  await call('set_clipboard',{text:secret});
  assert.equal(await call('get_clipboard'),secret);
  assert.ok((await call('wait_for_window',{owner:'Sprout',title:status,timeout_ms:500})).matched);
  assert.ok((await call('wait_for_dialog',{title:'Disposable missing dialog',timeout_ms:300},true)).timedOut);
  await controls(status);
  assert.match(await call('get_status'),/Mac OS 9/);
  const image=await call('screenshot',{x:10,y:32,width:460,height:355});
  assert.equal(image.mimeType,'image/png');
  const png=Buffer.from(image.data,'base64');
  assert.equal(png.readUInt32BE(16),460);
  assert.equal(png.readUInt32BE(20),355);
  console.log('PASS synthetic clipboard, window controls, dialog timeout and guest PNG');
  if(process.argv.includes('--scripting'))await scripting();
  if(process.argv.includes('--inventory'))await inventory();
  if(process.argv.includes('--workflow')){
    await workflow();
    await verifyMenus();
    console.log('PASS native Apple and system Help menus before and after changing foreground apps');
    assert.deepEqual(tools.map(t=>t.name).filter(name=>!successes.has(name)),[]);
    console.log('PASS all '+successes.size+' tools on the active guest');
  }
}finally{await close();}


// A native drag can hold the cooperative event loop past the one-second
// keep-alive timeout. Queue exactly one activation on the existing socket.
async function queuedActivation(){
  const q=(action)=>promisify(execFile)(process.execPath,['tools/native-qmp.mjs',action],
    {env:{...process.env,NATIVE_CLASSIC:'1'}});
  const name='Sprout';
  const {bounds}=await call('get_front_state',{owner:name,title:name});
  await call('mouse_move',{x:bounds.left+108,y:bounds.top+10});
  assert.equal(await call('ping'),'pong');
  if(exchanges.at(-1).connection==='close')assert.equal(await call('ping'),'pong');
  await q('hold-mouse');
  const start=Date.now();
  const [activation,release]=await Promise.allSettled([
    call('activate_app',{name:'Finder'}).then(result=>({result,ms:Date.now()-start})),
    pause(1000).then(()=>q('release-mouse'))
  ]);
  if(release.status==='rejected')throw release.reason;
  if(activation.status==='rejected')throw activation.reason;
  assert.equal(activation.value.result,'OK');
  assert.ok(activation.value.ms>=900,'Window tracking must delay the queued request');
  assert.equal(exchanges.at(-1).reused,true);
  assert.match(await call('get_front_window'),/^Front application: Finder\n/);
  assert.equal(await call('activate_app',{name}),'OK');
  assert.match(await call('get_front_window'),/^Front application: Sprout\n/);
  await pause(1500);
  assert.equal(await call('ping'),'pong');
  assert.equal(exchanges.at(-1).reused,false,'A truly idle socket should still expire');
  console.log('PASS queued activation after a long native drag, immediate foreground and idle close');
}

// Decode the guest's output independently of its PNG writer. Validate
// chunk checksums, color format, packed row widths and unfiltered data.
function verifyPng(response, depth, format) {
  assert.ok(!response.isError);
  const block=response.content[0], info=response.structuredContent;
  assert.equal(block.mimeType,'image/png');
  const bytes=Buffer.from(block.data,'base64');
  assert.equal(bytes.length,info.pngBytes);
  assert.equal(bytes.subarray(0,8).toString('hex'),'89504e470d0a1a0a');
  const width=Math.ceil(info.width/info.step), height=Math.ceil(info.height/info.step);
  assert.equal(bytes.readUInt32BE(16),width);
  assert.equal(bytes.readUInt32BE(20),height);
  assert.equal(bytes[24],depth);
  assert.equal(bytes[25],format);
  assert.match(info.signature,/^[0-9a-f]{8}$/);
  const blocks=[];
  let palette=false, end=false;
  for(let p=8;p<bytes.length;){
    const n=bytes.readUInt32BE(p),tag=bytes.toString('ascii',p+4,p+8);
    const data=bytes.subarray(p+8,p+8+n);
    assert.equal(crc32(bytes.subarray(p+4,p+8+n)),bytes.readUInt32BE(p+8+n));
    if(tag==='IDAT')blocks.push(data);
    if(tag==='PLTE')palette=n===248*3;
    p+=12+n;
    if(tag==='IEND')end=p===bytes.length;
  }
  assert.equal(palette,format===3);
  assert.ok(end);
  const pixels=inflateSync(Buffer.concat(blocks));
  const stride=1+Math.ceil(width*depth*(format===2?3:1)/8);
  assert.equal(pixels.length,stride*height);
  for(let i=0;i<height;i++)assert.equal(pixels[i*stride],0);
  assert.ok(pixels.some(x=>x!==0));
  return info;
}

async function visual(){
  const owner='Sprout', title=owner;
  const guard={owner,title};
  const page=await call('get_window_controls',guard);
  const {bounds}=page.controls.find(b=>b.label==='Hide Log');
  const region={x:bounds.left,y:bounds.top,width:bounds.right-bounds.left,height:bounds.bottom-bounds.top};
  const png=async(args,depth,format)=>verifyPng(await client.callTool({name:'screenshot',arguments:args}),depth,format);
  const state=await call('get_front_state',guard);
  assert.equal(state.owner,owner);
  assert.equal(state.title,title);
  assert.equal(state.dialog,false);
  assert.deepEqual(state.bounds,page.bounds);
  assert.deepEqual(state.menus.slice(0,4),['Apple','File','Edit','Window']);
  assert.ok(state.controls.some(c=>c.label==='Stop Server'));
  await call('get_front_state',{owner:'Wrong Owner'},true);
  await call('get_front_state',{title:'Not a Window'},true);
  const cap={x:0,y:30,width:333,height:31,max_width:120};
  const capped=await png(cap,8,2);
  assert.equal(capped.step,3);
  assert.ok(!(await call('wait_for_screen_change',{...cap,since:capped.signature,timeout_ms:0},true)).changed);
  assert.equal((await png({...cap,max_width:1},8,2)).step,333);
  assert.equal((await png({...cap,max_width:300,step:4},8,2)).step,4);
  console.log('PASS front state with guards, capped PNG previews and matching screen wait');
  const sizes=[];
  for(const [color,depth,format] of [['rgb',8,2],['mono',1,0],['indexed',8,3]]){
    const info=await png({window:true,...guard,color},depth,format);
    assert.equal(info.x,page.bounds.left);
    assert.equal(info.width,page.bounds.right-page.bounds.left);
    assert.equal(info.height,page.bounds.bottom-page.bounds.top);
    sizes.push(info.pngBytes);
  }
  // Exercise packed tail bits and a large, multi-IDAT screenshot as well as small windows.
  await png({...region,width:101,step:2,color:'mono'},1,0);
  const desktop=await png({color:'indexed'},8,3);
  assert.ok(desktop.width>=640 && desktop.height>=480 && desktop.pngBytes>4096);
  await call('screenshot',{window:true,owner:'Missing App'},true);
  await call('get_dialog_text',guard,true);
  await call('click_control',{...guard,label:'Missing Button'},true);
  await call('click_control',{label:'Hide Log',owner:'Finder'},true);
  assert.ok((await call('list_windows')).includes('Request Log'));
  const since=(await png({...region,detailed:true},8,2)).signature;
  const same=await call('screenshot',{...region,since});
  assert.ok(!same.changed && same.pngBytes===0 && same.signature===since);
  const timeout=await call('wait_for_screen_change',{...region,timeout_ms:200},true);
  assert.ok(timeout.timedOut && !timeout.changed && timeout.pngBytes===0 && timeout.elapsedMs>=200);
  assert.equal(await call('click_control',{...guard,label:'Hide Log'}),'OK');
  assert.equal(exchanges.at(-1).connection,'close');
  const next=await call('wait_for_screen_change',{...region,since,timeout_ms:1500});
  assert.ok(next.matched && next.changed && next.signature!==since);
  assert.equal(exchanges.at(-1).reused,false);
  assert.ok(!(await call('list_windows')).includes('Request Log'));
  assert.ok((await png({...region,since},8,2)).changed);
  assert.equal(await call('click_control',{...guard,label:'Show Log'}),'OK');
  assert.ok((await call('wait_for_window',{owner,title:'Request Log'})).matched);
  const quit=await call('get_menu_state',{owner,menu:'File',item:'Quit'});
  assert.ok(quit.enabled && !quit.checked && quit.shortcut==='Q');
  assert.equal((await call('get_menu_state',{owner,menu:'Edit',item:'Paste'})).enabled,false);
  await call('get_menu_state',{owner,menu:'Edit',item:'Missing Item'},true);
  console.log('PASS native guarded controls, menu state, screen wait, unchanged, window PNGs RGB/mono/indexed bytes',...sizes);
}

async function overwriteMetadata(){
  const path='Untitled:Overwrite '+Date.now().toString(36),filename='File.bin';
  const source=Buffer.alloc(384);
  source[1]=4;source.write('File',2);
  source.write('MCTSDemo',65);source[73]=8;
  source.writeUInt32BE(4,83);source.writeUInt32BE(9,87);
  source[122]=source[123]=129;
  source.writeUInt16BE(headerCRC(source),124);
  source.write('DATA',128);source.write('RESOURCES',256);
  await call('write_text',{path,text:'original'});
  const original=await call('get_file_info',{path});
  await call('upload_file',{path,filename,overwrite:true,data:source.toString('base64')});
  const updated=await call('get_file_info',{path});
  const actual=Buffer.from((await call('download_file',{path,filename})).data,'base64');
  assert.equal(original.file_type,'TEXT');
  assert.equal(original.creator,'ttxt');
  assert.equal(updated.fileId,original.fileId);
  assert.equal(updated.file_type,'MCTS');
  assert.equal(updated.creator,'Demo');
  assert.equal(updated.finderFlags & 0x2c00,0x0800);
  assert.equal(actual.toString('ascii',65,73),'MCTSDemo');
  assert.equal(actual[73] & 0x2c,8);
  assert.equal(actual.toString('ascii',128,132),'DATA');
  assert.equal(actual.toString('ascii',256,265),'RESOURCES');
  await call('upload_file',{path,filename,overwrite:true,macbinary:false,
      file_type:'TEXT',creator:'ttxt',data:Buffer.from('raw').toString('base64')});
  const raw=await call('get_file_info',{path});
  assert.equal(raw.fileId,original.fileId);
  assert.equal(raw.file_type,'TEXT');
  assert.equal(raw.creator,'ttxt');
  assert.equal(raw.finderFlags & 0x2c00,0);
  assert.equal(raw.resourceBytes,0);
  assert.equal(await call('read_text',{path}),'raw');
  console.log('PASS overwrite preserves file ID, updates both forks, type, creator and Finder flags');
}
async function development(){
  await overwriteMetadata();
  const path='MCP TLS:Sprout';
  const bin=readFileSync('scratch/classic/Sprout.bin');
  const file=await call('get_file_info',{path});
  assert.equal(file.file_type,'APPL');
  assert.equal(file.creator,'McPk');
  assert.equal(file.dataBytes,bin.readUInt32BE(83));
  assert.equal(file.resourceBytes,bin.readUInt32BE(87));
  const app=await call('get_application_info',{path});
  assert.equal(app.version,appVersion);
  assert.equal(app.architecture,'PowerPC');
  assert.equal(app.preferredBytes,1536*1024);
  assert.equal(app.minimumBytes,1024*1024);
  let offset=0;
  const entries=[];
  do{
    const r=await call('list_resources',{path,offset,limit:5});
    assert.equal(r.offset,offset);
    assert.ok(r.total<=128 && r.items.length && r.items.length<=5);
    entries.push(...r.items);
    offset=r.nextOffset;
    assert.equal(offset,entries.length<r.total?entries.length:null);
  }while(offset!==null);
  assert.equal(new Set(entries.map(r=>r.type+r.id)).size,entries.length);
  const sizes=await call('list_resources',{path,resource_type:'SIZE'});
  assert.equal(sizes.total,1);
  assert.ok(sizes.items[0].id===-1 && sizes.items[0].bytes===10);
  assert.equal((await call('list_resources',{path,resource_type:'NONE'})).total,0);
  const resource=async(resource_type,id)=>{
    const data=[];
    let offset=0;
    do{
      const part=await call('get_resource',{path,resource_type,id,offset,length:7});
      const bytes=Buffer.from(part.data,'base64');
      data.push(bytes);
      assert.ok(part.total<256 && bytes.length>0 && bytes.length<=7 && part.nextOffset===offset+bytes.length);
      offset=part.nextOffset;
      if(part.eof)break;
    }while(true);
    return Buffer.concat(data);
  };
  const icon=await call('get_resource',{path,resource_type:'icns',id:128,length:32768});
  const family=Buffer.from(icon.data,'base64');
  assert.ok(icon.eof && !icon.compressed && family.readUInt32BE(4)===family.length);
  assert.equal(family.toString('ascii',0,4),'icns');
  assert.ok(bin.includes(family),'Returned icon bytes must match the packaged resource fork');
  const size=await resource('SIZE',-1);
  assert.equal(size.readUInt32BE(2),app.preferredBytes);
  assert.equal(size.readUInt32BE(6),app.minimumBytes);
  assert.ok((await resource('vers',1)).includes(`Sprout ${appVersion}`));
  await call('get_resource',{path,resource_type:'SIZE',id:99},true);
  await call('get_resource',{path,resource_type:'SIZE',id:-1,offset:11},true);
  await call('edit_text',{path,old_text:'Sprout',new_text:'No'},true);
  console.log('PASS Finder info, PowerPC, SIZE, version, resource listing and raw pages, missing/invalid ranges');
}

// Exercise each reuse of the tool workspace. The data fork needs the extra
// terminator byte and the resource fork needs a second copy iteration.
async function forkBoundary(dir){
  const block=32768, fork=128+block, packet=Buffer.alloc(fork+block+128);
  const path=dir+':Boundary', destination=path+' copy', filename='Boundary.bin';
  packet[1]=8;packet.write('Boundary',2);packet.write('TEXTttxt',65);
  packet.writeUInt32BE(block,83);packet.writeUInt32BE(block+1,87);
  packet[122]=packet[123]=129;
  packet.writeUInt16BE(headerCRC(packet),124);
  packet.fill(65,128,fork);packet.write('END',fork-3);
  for(let i=0;i<=block;i++) packet[fork+i]=i%251;
  for(let offset=0;offset<packet.length;offset+=block){
    const data=packet.subarray(offset,offset+block).toString('base64');
    const r=await call('upload_file',{path,filename,total:packet.length,offset,data});
    assert.equal(r.nextOffset,Math.min(offset+block,packet.length));
    if(!offset) assert.equal((await call('search_files',{path:dir,name:'Boundary'})).files.length,0);
  }
  await call('copy_file',{source:path,destination});
  assert.ok((await call('compare_files',{source:path,destination})).equal);
  await call('edit_text',{path,old_text:'END',new_text:'LONG'},true);
  await call('edit_text',{path,old_text:'END',new_text:'NEW'});
  const cmp=await call('compare_files',{source:path,destination});
  assert.ok(!cmp.dataEqual && cmp.resourceEqual);
  packet.write('NEW',fork-3);
  for(let offset=0;offset<packet.length;offset+=block){
    const r=await call('download_file',{path,filename,offset,length:block});
    const actual=Buffer.from(r.data,'base64'), start=offset ? 0 : 128;
    assert.ok(actual.subarray(start).equals(packet.subarray(offset+start,offset+block)),
      'two-fork readback at '+offset);
  }
  console.log('PASS 32 KiB text edit, oversized replacement refused and 32 KiB + 1 resource fork preserved');
}
async function textEdits(dir,file,clone,initial){
  const same={source:file,destination:clone};
  const before=await call('compare_files',same);
  assert.ok(before.equal && before.dataEqual && before.resourceEqual);
  const from=initial.subarray(128,128+initial.readUInt32BE(83)).toString('ascii');
  const path=dir+':Data only';
  await call('write_text',{path,text:from});
  const different=await call('compare_files',{source:file,destination:path});
  assert.ok(!different.equal && different.dataEqual && !different.resourceEqual);
  assert.equal((await call('list_resources',{path})).total,0);
  await call('edit_text',{path,old_text:from,new_text:'X'.repeat(from.length)});
  const sameLength=await call('compare_files',{source:file,destination:path});
  assert.ok(!sameLength.dataEqual && !sameLength.resourceEqual);
  await call('get_application_info',{path},true);
  await call('edit_text',{path:clone,old_text:'Not present',new_text:'no'},true);
  assert.equal(await call('edit_text',{path:clone,old_text:from,new_text:'Café\nrepeat repeat'}),'Saved');
  await call('edit_text',{path:clone,old_text:'repeat',new_text:'ambiguous'},true);
  assert.equal(await call('read_text',{path:clone}),'Café\nrepeat repeat');
  const edited=await call('compare_files',same);
  assert.ok(!edited.equal && !edited.dataEqual && edited.resourceEqual);
  const after=await call('get_file_info',{path:clone});
  assert.equal(after.creator,'ttxt');
  assert.equal(after.resourceBytes,initial.readUInt32BE(87));
  assert.equal(await call('edit_text',{path:clone,old_text:'Café\nrepeat repeat',new_text:from}),'Saved');
  assert.ok((await call('compare_files',same)).equal);
  const nested=dir+':New Parent:Nested:File';
  const absent=await call('wait_for_file',{path:nested,state:'absent',timeout_ms:0});
  assert.ok(absent.matched && !absent.timedOut && absent.state==='absent' && absent.path===nested);
  for(const state of ['exists','stable']){
    const r=await call('wait_for_file',{path:nested,state,timeout_ms:250,
      ...(state==='stable'?{stable_ms:100}:{})},true);
    assert.ok(!r.matched && r.timedOut && r.state==='absent' && r.elapsedMs>=250);
  }
  const inspect=path=>call('wait_for_file',{path,state:'absent',timeout_ms:0},true);
  assert.match(await inspect('Unmounted Test Disk:Folder:File'),/-35/);
  assert.match(await inspect(dir),/-50/);
  assert.match(await inspect(file+':Nested:File'),/-120/);
  await call('create_folder',{path:dir+':New Parent'});
  await call('create_folder',{path:dir+':New Parent:Nested'});
  await call('write_text',{path:nested,text:'Now present'});
  assert.ok((await call('wait_for_file',{path:nested,timeout_ms:0})).matched);
  console.log('PASS absent parents, exists/stable timeout, later creation and invalid paths');
  const missing=dir+':No file';
  assert.ok((await call('wait_for_file',{path:missing,state:'absent',timeout_ms:0})).matched);
  assert.ok((await call('wait_for_file',{path:missing,timeout_ms:200},true)).timedOut);
  assert.ok((await call('wait_for_file',{path:clone,timeout_ms:0})).matched);
  const stable=await call('wait_for_file',{path:clone,state:'stable',stable_ms:200,timeout_ms:750});
  assert.ok(stable.matched && stable.elapsedMs>=200 && stable.resourceBytes===after.resourceBytes);
  console.log('PASS existing/absent/stable files, unique Mac Roman edits, both forks verified independently');
}

// The English OS 9.2.1 lab has a known set of extensions, panels, additions
// and suitcases. Check actual catalog names independently of the new routes.
async function inventory(){
  const root='Untitled:System Folder:';
  async function listing(path){
    const lines=[];
    let offset=0;
    do{
      const page=(await call('list_folder',{path,offset})).trimEnd().split(/\r?\n/);
      const next=page.at(-1).match(/^Next offset: (\d+)/);
      if(next)page.pop();
      lines.push(...page.filter(Boolean));
      if(!next)break;
      assert.ok(Number(next[1])>offset && Number(next[1])<1024);
      offset=Number(next[1]);
    }while(true);
    return lines;
  }
  async function walk(tool,detailed){
    const items=[];
    let total;
    do{
      const args=items.length?{offset:items.length}:{};
      if(detailed)args.detailed=true;
      const page=await call(tool,args);
      total??=page.total;
      assert.ok(total>0 && total<1024);
      assert.equal(page.total,total);
      assert.equal(page.offset,items.length);
      assert.equal(page.items.length,Math.min(32,total-items.length));
      items.push(...page.items);
      assert.equal(page.nextOffset,items.length<total?items.length:null);
    }while(items.length<total);
    return items;
  }
  const heap=async()=>Number((await call('get_status')).match(/free heap (\d+) KiB/)[1]);
  const folders=await listing(root);
  const before=await heap();
  for(const [tool,folder,name,type] of [
    ['list_extensions','Extensions','AppleScript','thng'],
    ['list_control_panels','Control Panels','TCP/IP','cdev'],
    ['list_scripting_additions','Scripting Additions','Standard Additions','osax'],
    ['list_fonts','Fonts','Geneva','FFIL']
  ]){
    const font=tool==='list_fonts';
    const brief=await walk(tool,false), full=await walk(tool,true);
    assert.deepEqual(brief,full.map(r=>font?{name:r.name,registered:true}:{name:r.name,enabled:r.enabled}));
    const sample=full.find(r=>r.name===name);
    assert.ok(sample && sample.version && !sample.alias);
    assert.equal(sample.file_type,type);
    assert.ok(sample.path.endsWith(':'+folder+':'+name));
    assert.ok(sample.resourceBytes>0 && sample.sizeBytes===sample.dataBytes+sample.resourceBytes);
    const query={name:name.toLowerCase(),limit:1};
    assert.deepEqual(await call(tool,{...query,detailed:true}),{total:1,offset:0,nextOffset:null,items:[sample]});
    assert.deepEqual((await call(tool,{...query,detailed:false})).items,[brief.find(r=>r.name===name)]);
    assert.deepEqual(await call(tool,{...query,offset:1}),{total:1,offset:1,nextOffset:null,items:[]});
    assert.deepEqual(await call(tool,{name:'Missing MCP item'}),{total:0,offset:0,nextOffset:null,items:[]});
    for(const args of [{name:''},{detailed:'yes'}])
      await assert.rejects(client.callTool({name:tool,arguments:args}),{code:-32602});
    if(font){
      assert.ok(sample.familyId===3 && sample.bitmap && sample.outline && sample.instances>1);
      const ornaments=full.find(r=>r.name==='Hoefler Text Ornaments');
      assert.ok(ornaments.path.endsWith(':Fonts:Hoefler Text'));
      assert.equal(ornaments.path,full.find(r=>r.name==='Hoefler Text').path);
    }else{
      const files=(await listing(root+folder+':')).filter(l=>!l.endsWith('\tfolder')).map(l=>l.split('\t')[0]);
      assert.deepEqual(full.filter(r=>r.enabled).map(r=>r.name).sort(),files.sort());
      assert.equal(sample.loaded,null);
      if(tool==='list_extensions')assert.ok(full.some(r=>r.loaded===true));
    }
    console.log('PASS inventory',tool,full.length,'items, paging, match, metadata, missing and invalid inputs');
  }
  const after=await heap();
  assert.ok(after>=before-16,'Unexpected heap loss during inventory');
  assert.deepEqual(await listing(root),folders,'Inventory must not create missing System folders');
  // Only write inert text in disabled folders on this disposable guest.
  for(const [tool,folder] of [['list_extensions','Extensions'],['list_control_panels','Control Panels']]){
    const disabled=folder+' (Disabled)', path=root+disabled;
    if(!folders.includes(disabled+':\tfolder'))await call('create_folder',{path});
    const name='MCP Café "'+Date.now().toString(36)+'"', text='Inert test document';
    await call('write_text',{path:path+':'+name,text});
    const result=await call(tool,{name:name.toLowerCase(),detailed:true});
    assert.equal(result.total,1);
    const [row]=result.items;
    assert.ok(row.name===name && row.path.endsWith(':'+disabled+':'+name));
    assert.equal(row.enabled,false);
    assert.equal(row.loaded,null);
    assert.equal(row.version,null);
    assert.equal(row.sizeBytes,text.length);
    assert.equal(row.resourceBytes,0);
    assert.equal((await call(tool,{name:name.replace('é','e')})).total,0);
  }
  console.log('PASS inventory disabled fixtures, Mac Roman, no resource fork, heap KiB',before,'->',after);
}

// English Mac OS 9.2.1 fixture. Scripts use synthetic values and a read-only
// Finder version query. No Script Editor, source file or helper is involved.
async function scripting() {
  const run=(source,timeout_ms,error=false)=>call('execute_applescript',{source,timeout_ms},error);
  const dictionary=(args,error=false)=>call('get_script_dictionary',args,error);
  assert.deepEqual(await run('return 6 * 7'),{result:'42'});
  assert.equal(exchanges.at(-1).connection,'close');
  assert.deepEqual(await run('-- no value'),{result:null});
  assert.equal((await run('return {"Café", 3, true}')).result,'{"Café", 3, true}');
  assert.equal((await run('tell application "Finder" to get version')).result,'"9.2"');
  const heap=async()=>Number((await call('get_status')).match(/free heap (\d+) KiB/)[1]);
  const before=await heap();
  const syntax=await run('return 1 +',3000,true);
  assert.deepEqual(syntax,{stage:'compile',errorNumber:-2741,timedOut:false,
    message:'Expected expression but found end of script.'});
  const failure=await run('error "Synthetic failure" number -1234',3000,true);
  assert.deepEqual(failure,{stage:'runtime',errorNumber:-1234,timedOut:false,message:'Synthetic failure'});
  const loop='repeat 1000000 times\nset x to 123\nend repeat\nreturn 0';
  const timeout=await run(loop,250,true);
  assert.ok(timeout.timedOut && timeout.stage==='timeout' && timeout.errorNumber===-1712);
  // The clipboard addition needs more than the default stack. An overrun stops the Mac.
  await run('set the clipboard to "stack"');
  assert.equal((await run('the clipboard')).result,'"stack"');
  // try catches the stop error too, so this loop must be left from the callback.
  const caught='repeat\ntry\ndelay 1\nend try\nend repeat';
  for(let i=0;i<3;i++) {
    const stuck=await run(caught,300,true);
    assert.ok(stuck.timedOut && stuck.errorNumber===-1712);
  }
  // Text for run script uses the same deadline. Parameters and other apps still go to the addition.
  assert.equal((await run('run script "return 6 * 7"')).result,'42');
  assert.equal((await run('run script "run script \\"return {1, 2}\\""')).result,'{1, 2}');
  assert.equal((await run('run script "on run {a, b}" & return & "return a + b" & return & "end run" with parameters {2, 3}')).result,'5');
  assert.match((await run('tell application "Finder" to run script "path to me as string"')).result,/:Finder"$/);
  assert.deepEqual(await run('run script "error \\"Inner\\" number -1234"',3000,true),
    {stage:'runtime',errorNumber:-1234,timedOut:false,message:'Inner'});
  for(const body of ['"repeat" & return & "end repeat"',
      '"repeat" & return & "try" & return & "delay 1" & return & "end try" & return & "end repeat"']) {
    const endless=await run('run script '+body,300,true);
    assert.ok(endless.timedOut && endless.errorNumber===-1712);
  }
  assert.equal((await run('ignoring application responses\nrun script "return 1"\nend ignoring\nreturn 2')).result,'2');
  const ignoredEndless=await run('ignoring application responses\nrun script "repeat" & return & "end repeat"\nend ignoring',300,true);
  assert.ok(ignoredEndless.timedOut && ignoredEndless.errorNumber===-1712);
  assert.equal((await run('return 7'.padEnd(8192))).result,'7');
  const large='set s to "abcdefgh"\nrepeat 11 times\nset s to s & s\nend repeat\nreturn s';
  assert.match(await run(large,3000,true),/exceeds 8192/);
  assert.equal(await call('ping'),'pong');
  console.log('PASS native script, no value, Mac Roman list, Finder event, compile/runtime errors, timeout, sizes and recovery');

  const path='Untitled:System Folder:Finder';
  const a=await dictionary({app:'Finder',limit:64});
  const b=await dictionary({path,offset:a.nextOffset,limit:64});
  assert.equal(a.total,120);
  assert.equal(a.nextOffset,64);
  assert.equal(b.nextOffset,null);
  const entries=[...a.entries,...b.entries];
  assert.equal(entries.length,a.total);
  assert.equal(entries.filter(e=>e.kind==='command').length,26);
  assert.ok(entries.some(e=>e.name==='open' && e.code==='odoc' && e.eventClass==='aevt'
                    && e.parameters.includes('using')));
  assert.ok(entries.some(e=>e.kind==='class' && e.name==='file' && e.properties.includes('creator type')));
  assert.deepEqual((await dictionary({path,offset:a.total})).entries,[]);
  assert.match(await dictionary({app:'Sprout'},true),/No static AppleScript dictionary/);
  assert.match(await dictionary({app:'Absent Script Fixture'},true),/not running/);
  assert.match(await dictionary({path:'Untitled:Absent Script Fixture'},true),/-43/);
  const raw=await client.callTool({name:'get_script_dictionary',arguments:{path,limit:1}});
  assert.match(raw.content[0].text,/Command open .*Parameters: using/);
  for(let i=0;i<4;i++) {
    assert.equal((await run('return 5 + 6')).result,'11');
    assert.equal((await dictionary({path,limit:1})).entries.length,1);
  }
  const after=await heap();
  assert.ok(after>=before-16,'Unexpected loss of guest heap after script and resource cleanup');
  console.log('PASS Finder 26 commands / 94 classes, path and process, text, paging, absent app and aete, heap KiB',before,'->',after);
}

// Only the restricted Sprout snapshot has this disposable profile. Leave
// files inside the overlay, which QEMU discards on exit.
async function workflow(){
  await visual();
  await development();
  await scripting();
  await inventory();
  const editor='SimpleText';
  const disks=await call('get_volumes');
  assert.match(disks,/untitled:/i);
  const mounted=await call('wait_for_volume',{name:'UNTITLED:',timeout_ms:0});
  assert.ok(mounted.matched && mounted.state==='mounted' && mounted.path.toLowerCase()==='untitled:');
  const label='Unmøunted "Disc"'.padEnd(31,'x');
  const gone=await call('wait_for_volume',{name:label+':',state:'unmounted',timeout_ms:0});
  assert.ok(gone.matched && gone.state==='unmounted' && gone.name===label && gone.path===null);
  const previous_names=disks.trimEnd().split(/\r?\n/).map(line=>line.split(':\t')[0]);
  while(previous_names.length<128)previous_names.push('Previous '+previous_names.length);
  assert.ok((await call('wait_for_volume',{previous_names,timeout_ms:0},true)).timedOut);
  const timeout=await call('wait_for_volume',{name:'Untitled',state:'unmounted',timeout_ms:100},true);
  assert.ok(!timeout.matched && timeout.timedOut);
  console.log('PASS volume states, 31-character Mac Roman label, 128-name baseline and timeout');
  assert.ok(!(await call('list_processes')).includes(editor),'Begin with SimpleText closed');
  const network=await call('get_network_info');
  assert.equal(network.ipAddress,'10.0.2.15');
  assert.equal(network.dhcpEnabled,true);
  const info=await call('get_system_info');
  assert.ok(info.displays.some(d=>d.main && d.width>=640 && d.height>=480));
  const dir='Untitled:Log Test '+Date.now().toString(36);
  const leaf='Log Test.txt', file=dir+':'+leaf;
  const text='Sprout sample', changed='Tool names only';
  await call('create_folder',{path:dir});
  await call('write_text',{path:file,text});
  await call('write_text',{path:file,text:'No overwrite'},true);
  assert.equal(await call('read_text',{path:file}),text);
  assert.ok((await call('list_folder',{path:dir+':'})).includes(leaf));
  const front=async name=>{
    for(let i=0;i<15;i++){
      await pause(250);
      if((await call('get_status')).includes('Front: '+name+','))return;
    }
    assert.fail('Expected '+name+' in front');
  };
  const key=async (key,modifiers='cmd')=>{
    await call('key_press',{key,modifiers});
    await pause(350);
  };
  assert.ok((await call('wait_for_process',{name:editor,state:'exited',timeout_ms:0})).matched);
  assert.ok((await call('wait_for_process',{name:editor,timeout_ms:150},true)).timedOut);
  await call('launch_app',{creator:'ttxt'});
  assert.ok((await call('wait_for_process',{name:editor})).matched);
  await front(editor);
  await call('send_appleevent',{app:editor,event:'oapp'});
  await call('open_document',{app:editor,path:file});
  await front(editor);
  const page=await call('wait_for_window',{owner:editor,title:leaf,timeout_ms:3000});
  assert.ok(page.matched && (await call('get_front_window')).includes(leaf));
  assert.match(await call('list_menus'),/Edit/);
  assert.match(await call('get_menu_items',{menu:'Edit'}),/Select All/);
  // Same SDK connection, no client sleeps or retries between activating an
  // app and observing its foreground window and menus. Re-select each app.
  for(let round=0;round<3;round++) {
    for(const name of ['Finder','Finder',editor,editor]){
      assert.equal(await call('activate_app',{name}),'OK');
      const win=await call('get_front_window');
      assert.equal(win.split('\n')[0],'Front application: '+name);
      const menus=(await call('list_menus')).split('\n');
      assert.equal(menus.includes('Special'),name==='Finder');
      if(name===editor)assert.ok(win.includes(leaf));
    }
  }
  assert.match(await call('activate_app',{name:'No such app 042'},true),/not running.*-600/);
  assert.ok((await call('get_front_window')).includes(leaf));
  await call('activate_app',{name:'Finder'});
  assert.match(await call('get_menu_items',{menu:'Special'}),/Restart/);
  assert.match(await call('click',{x:220,y:10},true),/menu_select or key_press/);
  assert.equal(await call('ping'),'pong');
  await call('activate_app',{name:editor});
  assert.ok((await call('get_front_window')).includes(leaf));
  await call('menu_select',{menu:'Edit',item:'Select All'});
  await key('c');
  assert.equal(await call('get_clipboard'),text);
  console.log('PASS 12 immediate foreground and menu checks, missing app, menu bar guard, shortcut and clipboard');
  const x=page.bounds.left+20,y=page.bounds.top+32;
  await call('mouse_move',{x,y});
  await call('click',{x,y});
  assert.equal(exchanges.at(-1).connection,'close');
  const tile=await call('screenshot',{x,y,width:16,height:16});
  assert.equal(tile.mimeType,'image/png');
  assert.equal(exchanges.at(-1).reused,false);
  await call('mouse_drag',{x1:x,y1:y,x2:x+44,y2:y});
  await front(editor);
  assert.ok((await call('get_front_window')).includes(leaf));
  await call('menu_select',{menu:'Edit',item:'Select All'});
  await key('c');
  assert.equal(await call('get_clipboard'),text);
  await call('type_text',{text:changed});
  await key('s');
  assert.equal((await call('read_text',{path:file})).trim(),changed);
  await key('f');
  const dialog=await call('wait_for_dialog',{owner:editor,timeout_ms:2000});
  assert.ok(dialog.matched);
  assert.ok((await call('get_window_controls',{owner:editor})).controls.length>0);
  await key('escape','');
  await front(editor);
  assert.ok((await call('get_front_window')).includes(leaf));
  // A successful send can still leave an unsaved document waiting for input.
  await call('menu_select',{menu:'Edit',item:'Select All'});
  await pause(350);
  await call('type_text',{text:'Unsaved example'});
  await pause(350);
  const quit=async()=>assert.match(await call('quit_app',{name:editor}),/^Quit request sent/);
  await quit();
  assert.ok((await call('wait_for_dialog',{owner:editor,timeout_ms:3000})).matched);
  assert.ok((await call('list_processes')).includes(editor));
  const prompt=await call('get_dialog_text',{owner:editor});
  assert.ok(prompt.owner===editor && !prompt.truncated);
  assert.match(prompt.text,/Save changes/i);
  assert.ok(prompt.text.includes(leaf),'Dialog text: '+prompt.text);
  const modal=await call('get_front_state',{owner:editor});
  assert.ok(modal.dialog && modal.controls.some(c=>c.label==='Cancel'));
  assert.equal(modal.text,prompt.text);
  await call('click_control',{owner:'Finder',label:'Cancel'},true);
  assert.ok((await call('wait_for_process',{name:editor,state:'exited',timeout_ms:200},true)).timedOut);
  assert.equal(await call('click_control',{owner:editor,label:'Cancel'}),'OK');
  assert.equal(exchanges.at(-1).connection,'close');
  await pause(350);
  await front(editor);
  assert.ok((await call('get_front_window')).includes(leaf));
  await key('s');
  assert.equal((await call('read_text',{path:file})).trim(),'Unsaved example');
  await quit();
  assert.ok((await call('wait_for_process',{name:editor,state:'exited',timeout_ms:4000})).matched);
  console.log('PASS process start, blocked quit, save message with document name, named Cancel and exit');
  assert.ok(!(await call('list_processes')).includes(editor));
  assert.equal(await call('activate_app',{name:'Sprout'}),'OK');
  assert.match(await call('get_front_window'),/^Front application: Sprout\n/);
  console.log('PASS serving in the background, editor launch, input, menus, modal quit prompt, cancel, save and verified exit');
  const folder=dir+':Copies', clone=folder+':'+leaf;
  const filename='sample.bin';
  const get=async path=>{
    const r=await call('download_file',{filename,path});
    assert.ok(r.macbinary && r.eof);
    const data=Buffer.from(r.data,'base64');
    assert.equal(data.readUInt32BE(83),changed.length);
    assert.ok(data.readUInt32BE(87)>0);
    return data;
  };
  const initial=await get(file);
  await call('create_folder',{path:folder});
  await call('copy_file',{source:file,destination:clone});
  await call('copy_file',{source:file,destination:clone},true);
  assert.deepEqual(await get(clone),initial);
  await textEdits(dir,file,clone,initial);
  await forkBoundary(dir);
  const newName='Moved.txt';
  await call('rename_file',{source:clone,new_name:newName});
  await call('move_file',{source:folder+':'+newName,destination:dir+':'+newName});
  const matches=await call('search_files',{path:dir,name:newName});
  assert.equal(matches.files.length,1);
  assert.equal(matches.files[0].resourceBytes,initial.readUInt32BE(87));
  await call('upload_file',{filename,path:clone,data:initial.toString('base64')});
  assert.deepEqual(await get(clone),initial);
  console.log('PASS no-overwrite, copy, rename, move, search and byte-identical two-fork MacBinary round trip');
  const path=folder+':Chunks', bytes=Buffer.alloc(65539);
  for(let i=0;i<bytes.length;i++)bytes[i]=i%251;
  const common={filename:'test.dat',path,macbinary:false};
  const send=async(offset,error=false)=>call('upload_file',{...common,offset,total:bytes.length,
    data:bytes.subarray(offset,offset+32768).toString('base64')},error);
  assert.equal((await send(0)).nextOffset,32768);
  assert.match(await send(32769,true),/offset/);
  assert.ok(!(await call('list_folder',{path:folder+':'})).includes('Chunks'));
  assert.equal((await send(32768)).nextOffset,65536);
  assert.ok((await send(65536)).eof);
  for(const offset of [0,32768,65536]){
    const chunk=await call('download_file',{...common,offset,length:32768});
    assert.deepEqual(Buffer.from(chunk.data,'base64'),bytes.subarray(offset,offset+32768));
    assert.equal(chunk.nextOffset,Math.min(offset+32768,bytes.length));
  }
  console.log('PASS three-chunk 65,539-byte transfer, offset rejection and unpublished partial file');
}
