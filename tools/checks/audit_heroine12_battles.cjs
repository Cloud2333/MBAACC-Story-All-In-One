// Headless differential audit against the locally archived 2013 engine.
// Run from MBAACC_CN. All script control flow, validation, conditions, expressions,
// calls, macros and button targets use original JavaScript. No browser, media or timers.
'use strict';
const fs = require('node:fs'), vm = require('node:vm'), assert = require('node:assert/strict');
const root = '.build/tmfools2013/', out = root + 'battle-audit/';
fs.mkdirSync(out, {recursive:true});
const read = p => fs.readFileSync(p, 'utf8').replace(/^\uFEFF/, '');
const engine = file => read(root + 'site/engine/' + file + '.js');
const ad = engine('adSphere');
function part(a, b) {
    let i=ad.indexOf(a), j=ad.indexOf(b,i);
    assert.ok(i>=0 && j>i);
    return ad.slice(i,j);
}
const code = [engine('hash'),engine('validate'),engine('sphereScript'),
    'var ' + part('MacroDefine=function','MessageLayerParent=function').trim().replace(/,$/,';'),
    part('function jumpButtonLabel(', 'function clickEvent(')].join('\n');
const chapters = Array.from(read('tools/builders/build_heroine12.py').matchAll(/\((\d+),\s+"([a-f0-9]{32})"\)/g));
assert.equal(chapters.length,13);
const results = [], report = [];
const pristine = process.argv.includes('--original');
const mediaTags = new Set(['image','button','layopt','move','playse','playbgm','fadeinbgm','fadeoutbgm',
    'xchgbgm','quake','trans','wait','locate','position','stopse','fadeoutse']);
const keys = ['storage','graphic','layer','buf','time','path','affine','o2_path','left','top','opacity',
    'o2_zoom','o2_rotate','method','accel','x','y','vmax','hmax','delay','frame','target'];
for (const [,chapter,hash] of chapters) {
    const id=chapter.padStart(2,'0');
    const path=root+'site/'+hash+'.js';
    const buf=fs.readFileSync(path);
    const raw=buf.toString(buf[0]===255?'utf16le':'utf8');
    const original=JSON.parse(raw.match(/_callBackInit\((.*)\)\s*;?\s*$/s)[1]);
    const built=JSON.parse(read('extra/heroine12/chapters/'+id+'.json'));
    const units=JSON.parse(read(root+'extract/ch'+id+'.json')), zh=JSON.parse(read(root+'zh/ch'+id+'.json'));
    const mapped = new Map(), pcMap=[];
    for(const u of units) u.nodes.forEach(({idx},i)=>mapped.set(idx,i ? null : zh[u.id]));
    for(const key of ['mkf','imagelist','soundlist']) assert.deepEqual(built[key],original[key]);
    let pc=0, control=0;
    const repairs=[];
    const scriptData=original.script.map(({name,vars},idx)=>{
        let args=Array.isArray(vars)?{}:vars;
        pcMap.push(pc);
        let node={name,vars:args};
        if (mapped.has(idx)) {
            assert.ok(['text','ruby','r'].includes(name.toLowerCase()));
            if (mapped.get(idx)===null) return {name,args};
            node={name:'text',vars:{text:{val:mapped.get(idx),type:'normal'}}};
            if(args.o2_cond)node.vars.o2_cond=args.o2_cond;
        } else control++;
        // Whitelist the only differences allowed beyond Chinese text grouping.
        const before=name;
        if(chapter==='1' && name==='綾香_ウィッチクラフト　damage=500') {
            assert.deepEqual(args,{});
            name='綾香_ウィッチクラフト';args={damage:{val:'500'}};
        } else if(chapter==='12' && name==='effect_フラッシュ') {
            assert.deepEqual(args,{});
            name='effect_フラッシュ白';
        } else if(name==='battle_game_win'){
            assert.deepEqual(args,{o2_cond:{val:'tf.finish == false && tf.enemy.hp <= 0'}});
            name='戦闘勝利';
        }
        if(before!==name){node={name,vars:args};repairs.push({idx,pc,before,name});}
        assert.deepEqual(built.script[pc],node,'ch'+id+' original '+idx+' compiled '+pc);
        pc++;
        return pristine ? {name:before,args:Array.isArray(vars)?{}:vars} : {name,args};
    });
    assert.equal(pc,built.script.length);
    const fights=scriptData.filter(n=>n.name==='callbattle').length;
    const summary={chapter:id,hash,original:scriptData.length,compiled:pc,unchanged:control-repairs.length,fights,repairs};
    report.push(summary);
    if(!fights){console.log(id,summary.original,pc,'story only');continue;}
    const seen = new Set(), events = new Set(), unexpected = new Set(), expressions=new Set();
    const context=vm.createContext({sphereScript:{scriptData}, setTimeout(){}, c_alert(m){throw Error(m);},
        c_log(m){if(!/^\d+ \//.test(m))unexpected.add(m);},
        browser:{isIOs:false,isAndroid:false,isIE:false}, extensions:{rules:{},preTagActions(){return {};},endTagActions(){return {};}}});
    vm.runInContext(code,context);
    // Stub only presentation. Still apply tag guards, including side effects.
    const keep = new Set(['if','else','elsif','endif','macro','endmacro','label','jump','call','return','button','eval']);
    for(const k of Object.keys(context)) if(k.startsWith('ss_') && !keep.has(k.slice(3))) {
        context[k]=a=>{ if(context.startScript(a)) context.endScript(); };
    }
    context.ss_emb=vm.runInContext('(function(a){if(startScript(a)){eval(a.o2_exp);endScript();}})',context);
    context.openUrl=()=>{context.done=true;};
    context.ss_s=a=>{if(context.startScript(a))context.sphereProp.sStop=true;};
    const queue=[''], paths=[];
    let trace, hp, record, prev, resultsSeen, ticks, menus, media;
    const prop=()=>context.sphereProp;
    function addEvent() {
        if(!record || prop().macroNowReading)return;
        const idx=prop().currentLine,{name,args}=scriptData[idx];
        if (['label','text','r','ruby','macro','endmacro','else','endif'].includes(name))return;
        const pc=pcMap[idx];
        trace.push(pc);
        seen.add(pc);
        if (name==='eval'||name==='if') expressions.add(args.o2_exp.val);
        if(name==='eval' && /^tf\.battle_result = '(win|lose)'/.test(args.o2_exp.val)){
            const tf=context.tf;
            resultsSeen.push([tf.callback,tf.select_list,tf.battle_turn,args.o2_exp.val.split("'")[1],tf.enemy.hp,tf.unit,tf.units[tf.unit]?.hp??null]);
        }
    }
    context.extensions.preTagActions=()=>{addEvent();return {};};
    // Original jumpLabel positions the interpreter on the label before
    // ssAnalyzer increments the instruction pointer, so observe the jump here.
    const jump=context.jumpLabel;
    context.jumpLabel=target=>{
        const ok=jump(target);
        assert.ok(ok,target);
        if(record && /__(event_|case_)/.test(target))events.add(pcMap[prop().currentLine]);
        return ok;
    };
    const start=context.startScript;
    context.startScript=args=>{
        if(!start(args)) return false;
        const idx=prop().currentLine, tag=scriptData[idx].name.toLowerCase();
        if(record && mediaTags.has(tag)){
            const fields=keys.filter(k=>k in args).map(k=>k+'='+args[k]);
            media.push(pcMap[idx]+'|'+fields.join('|'));
            const image=tag==='image'?args.storage:(args.graphic||args.frame);
            if(image)assert.ok(fs.existsSync('extra/heroine12/'+original.imagelist[image]),image);
            if(tag.includes('bgm') || tag.endsWith('se')){
                if(args.storage)assert.ok(fs.existsSync('extra/heroine12/'+original.soundlist[args.storage]+'.ogg'),args.storage);
            }
        }
        return true;
    };
    const rules=context.getValidateRule,cache={};
    context.getValidateRule=k=>Object.assign({},cache[k]??=rules(k));
    const validate=context.validate;
    context.validate=(k,a,macro)=>{
        if(macro)addEvent();
        return validate(k,a,macro);
    };
    context.eventCheck=()=>{
        const p=prop(), tf=context.tf;
        if(++ticks>100000)throw Error('runaway');
        if(context.done || p.sStop)return false;
        const idx=p.currentLine, n=scriptData[idx];
        record=(!p.macroNowReading && n.name==='callbattle') || p.macroStack.some(m=>m.macroName==='callbattle');
        if(record && !p.macroNowReading && n.name==='label' && /__(event_|case_)/.test(n.args.name.val)) events.add(pcMap[idx]);
        if(record && tf.enemy?.hp!==undefined && tf.units && !p.macroNowReading && Object.keys(tf.units).length) {
            const cur=JSON.stringify([tf.enemy.hp,...Object.values(tf.units).map(v=>v.hp)]);
            if(cur!==prev){hp.push(JSON.parse(cur));prev=cur;}
        }

        return true;
    };
    while(queue.length){
        const prefix=queue.pop();
        let path='', buttons=[];
        ticks=0;trace=[];hp=[];prev='';resultsSeen=[];record=false;menus=[];media=[];
        Object.assign(context,{done:false,f:{},sf:{},tf:{},mp:{},sphereProp:{
            currentLine:0,call:[],macroDefine:{},macroStack:[],macroNowReading:false,ifStack:[],
            historyLayer:{addHistory(){}},messageLayer:[{},{},{}],imageLayer:Array(8).fill({}),
            currentMessageLayer:{setSelectButton(b){buttons.push(b);}}
        }});
        try{
            while(!context.done) {
                context.ssAnalyzer();
                if(context.done)break;
                assert.ok(buttons.length>0,'[s] without buttons');
                let pick=buttons[0];
                if(pick.target.includes('battle_game_lose_retry')) break;
                if(pick.target.includes('unit_selected_')){
                    const opts=buttons.map(b=>b.target.slice(-1)).join('');
                    menus.push(opts);
                    if(path.length>=prefix.length)for(const alt of opts.slice(1))queue.push(path+alt);
                    const selected=prefix[path.length]??opts[0];
                    pick=buttons.find(b=>b.target.endsWith('_'+selected));
                    path+=selected;
                }
                assert.ok(context.jumpButtonLabel(pick.target));
                buttons=[];
            }
        }catch(e){console.error(id,path,prop().currentLine,scriptData[prop().currentLine],context.tf);throw e;}
        assert.ok(resultsSeen.length>0);
        paths.push({path,menus,results:resultsSeen,hp,trace,media});
    }
    Object.assign(summary,{paths:paths.length,events:[...events].sort((a,b)=>a-b),reached:[...seen].sort((a,b)=>a-b),unexpected:[...unexpected],expressions:[...expressions]});
    console.log(id,summary.original,pc,'paths',paths.length,'unexpected',summary.unexpected);
    results.push({id,paths});
    if(!pristine)assert.deepEqual(summary.unexpected,[]);
}
assert.equal(report.reduce((sum,ch)=>sum+ch.repairs.length,0),11);
fs.writeFileSync(out+(pristine?'uncorrected-audit.json':'original-audit.json'),JSON.stringify(report,null,2));
fs.writeFileSync(out+(pristine?'web-uncorrected.json':'web-routes.json'),JSON.stringify(results));
if(!pristine && fs.existsSync(out+'web-uncorrected.json')){
    const summary=chs=>chs.map(({id,paths})=>[id,paths.map(({path,menus,results})=>[path,menus,results])]);
    assert.deepEqual(summary(results),summary(JSON.parse(read(out+'web-uncorrected.json'))));
    console.log('Menus, outcomes and final active HP match the unmodified web scripts.');
}