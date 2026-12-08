const core=require('../build/Release/os_core.node');
for(const name of ['schedule','detectDeadlock']){const async=core[name].async;core[name]=()=>{throw Error('Synchronous server path called: '+name)};core[name].async=async;}
