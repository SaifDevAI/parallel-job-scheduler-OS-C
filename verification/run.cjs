const fs=require('fs'),{spawn}=require('child_process');
fs.mkdirSync('/evidence',{recursive:true});let step=0;
async function run(label,cmd,args,options={}) {
 const file='/evidence/'+String(++step).padStart(2,'0')+'-'+label+'.log';
 fs.appendFileSync('/evidence/commands.log','\n$ cd /audit-src && '+[cmd,...args].join(' ')+'\n');
 const output=fs.createWriteStream(file);const child=spawn(cmd,args,{cwd:'/audit-src',...options});
 for(const stream of [child.stdout,child.stderr])stream.on('data',data=>{output.write(data);fs.appendFileSync('/evidence/commands.log',data);process.stdout.write(data);});
 const code=await new Promise((resolve,reject)=>{child.on('error',reject);child.on('close',resolve);});
 await new Promise(resolve=>output.end(resolve));fs.appendFileSync('/evidence/commands.log','\n[exit '+code+']\n');
 fs.appendFileSync('/evidence/status.jsonl',JSON.stringify({step,label,cmd,args,code,file})+'\n');return code;
}
(async()=>{
 await run('environment','sh',['-lc','node --version; npm --version; gcc --version; uname -a']);
 await run('install','npm',['install']);
 const build=await run('build','npm',['run','build']);if(build){fs.writeFileSync('/evidence/STOPPED','Build failed: '+build);process.exitCode=1;return;}
 await run('addon-file','sh',['-lc','ls -l build/Release/os_core.node; file build/Release/os_core.node']);
 const serverLog=fs.openSync('/evidence/npm-start.log','w');
 const server=spawn('npm',['start'],{cwd:'/audit-src',env:{...process.env,PORT:'3000',HOST:'0.0.0.0'},stdio:['ignore',serverLog,serverLog]});
 fs.writeFileSync('/evidence/server-npm.pid',String(server.pid));fs.appendFileSync('/evidence/commands.log','\n$ cd /audit-src && PORT=3000 HOST=0.0.0.0 npm start > /evidence/npm-start.log 2>&1 &\n');
 server.unref();fs.closeSync(serverLog);
 for(let i=0;i<100;i++){try{const r=await fetch('http://127.0.0.1:3000');if(r.status===200)break;}catch{}await new Promise(r=>setTimeout(r,100));}
 await run('dashboard-http','node',['-e',"fetch('http://127.0.0.1:3000').then(async r=>{console.log('HTTP',r.status);console.log((await r.text()).slice(0,260));if(r.status!==200)process.exitCode=1})"]);
 await run('npm-test','npm',['test']);
 await run('c-demos','sh',['-lc','npm run test:c']);
 await run('process-snapshot','sh',['-lc','ps -eo pid,ppid,stat,args; ipcs -m']);
 await run('additional-checks','node',['verification/checks.cjs']);
 await run('c-instrumentation','sh',['verification/instrument.sh']);
 await run('source-evidence','node',['verification/source.cjs']);
 await run('final-ipc-snapshot','sh',['-lc','ps -eo pid,ppid,stat,args; ipcs -m']);
 fs.writeFileSync('/evidence/DONE','Finished all audit commands');
})().catch(error=>{console.error(error);fs.writeFileSync('/evidence/ERROR',String(error.stack));process.exitCode=1;});
