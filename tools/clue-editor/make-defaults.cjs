// Refresh shipped gameplay defaults after running repair_seed.py.
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,f),'utf8');
const data=vm.runInNewContext(read('repair-data.js')+'\n'+read('repair-config.js')+
  '\nrepairCatalog(Object.entries(defaults).map(([id,repair])=>({id,repair})))');
fs.writeFileSync(path.resolve(__dirname,'../../gameplay/repairs/defaults.json'),JSON.stringify(data,null,2)+'\n');
