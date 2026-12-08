const fs=require('fs'),{spawnSync}=require('child_process');
let log='Signal robustness probes: source code is unchanged; producer posts are delayed 150ms by wrappers, and a real non-restarting signal interrupts the parent wait at 30ms.\n';
for(const [cmd,args]of [['gcc',['-pthread','verification/sem-signal-probe.c','-o','/evidence/probes/sem-signal']],['/evidence/probes/sem-signal',[]],['gcc',['-pthread','verification/shm-signal-probe.c','-o','/evidence/probes/shm-signal']],['/evidence/probes/shm-signal',[]]]){const r=spawnSync(cmd,args,{cwd:'/audit-src',encoding:'utf8'});log+='\n$ '+[cmd,...args].join(' ')+'\n'+r.stdout+r.stderr+'\n[exit '+r.status+']\n';}
fs.writeFileSync('/evidence/13-signal-probes.log',log);fs.appendFileSync('/evidence/commands.log',log);console.log(log);
