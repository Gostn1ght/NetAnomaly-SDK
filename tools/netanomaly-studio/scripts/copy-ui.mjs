import {copyFile} from 'node:fs/promises';
for(const file of ['index.html','studio.css']) await copyFile(file,'web/'+file);
