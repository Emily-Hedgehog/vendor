// Legacy command. Refresh all consumers from the installed game together.
const {execFileSync}=require('node:child_process');
execFileSync(process.platform==='win32'?'python':'python3',
  [require('node:path').join(__dirname,'seed.py'),...process.argv.slice(2)],{stdio:'inherit'});
