'use strict';
const {app, BrowserWindow, protocol, net, session, Menu} = require('electron');
const {join} = require('node:path');
const {pathToFileURL} = require('node:url');
protocol.registerSchemesAsPrivileged([{scheme:'studio',privileges:{standard:true,secure:true,supportFetchAPI:true}}]);
const home='studio://local/index.html';
app.whenReady().then(()=>{
  protocol.handle('studio',request=>{
    const url=new URL(request.url);
    const files={'/index.html':'index.html','/studio.js':'studio.js','/studio.css':'studio.css'};
    const file=Object.hasOwn(files,url.pathname)?files[url.pathname]:null;
    if(url.hostname!=='local'||request.method!=='GET'||!file) return new Response(null,{status:404});
    return net.fetch(pathToFileURL(join(__dirname,'web',file)).href);
  });
  const ses=session.defaultSession;
  ses.setPermissionRequestHandler((_contents,_permission,callback)=>callback(false));
  ses.setPermissionCheckHandler(()=>false);
  ses.on('will-download',(_event,item)=>{
    item.setSaveDialogOptions({title:'Сохранить из NetAnomaly Studio',defaultPath:item.getFilename()});
  });
  Menu.setApplicationMenu(null);
  const win=new BrowserWindow({width:1450,height:910,minWidth:750,minHeight:560,backgroundColor:'#101419',webPreferences:{sandbox:true,contextIsolation:true,nodeIntegration:false,webviewTag:false,spellcheck:false}});
  win.webContents.setWindowOpenHandler(()=>({action:'deny'}));
  win.webContents.on('will-navigate',(event,url)=>{if(url!==home)event.preventDefault()});
  win.loadURL(home);
});
app.on('window-all-closed',()=>app.quit());
