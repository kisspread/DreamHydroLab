const fs=require('node:fs'),path=require('node:path'),{pathToFileURL}=require('node:url');
(async()=>{
 const source=process.argv[2]||'X:/OpenSources/WateryJS';
 const mod=await import(pathToFileURL(path.join(source,'src/spectrum.js')));
 const bands=mod.detailedBands;
 const bytes=mod.bakeWaveAtlasCPU(mod.prepareSpectra(bands,{seed:6138}),0,bands);
 if(bytes.length!==16777216) throw Error('Incompatible atlas layout');
 fs.writeFileSync(process.argv[3]||path.resolve(__dirname,'../Resources/Wind.bin'),bytes);
})();