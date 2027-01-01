// Convert the bundled DATs to a compact, offline table for the poster wall.
import fs from 'node:fs';
const root = new URL('../', import.meta.url);
for (const [platform, path] of [
  ['arcade','FBNeo/dats/FinalBurn Neo (ClrMame Pro XML, Arcade only).dat'],
  ['mame','mame-2003-plus/metadata/mame2003-plus.xml']
]) {
  const xml = fs.readFileSync(new URL('third_party/libretro/'+path,root),'utf8');
  const rows = [];
  for (const [,attrs,body] of xml.matchAll(/<game ([^>]+)>([\s\S]*?)<\/game>/g)) {
    const attr = key => attrs.match(new RegExp('\\b'+key+'="([^"]*)"'))?.[1] || '';
    const field = key => (body.match(new RegExp('<'+key+'>([^<]*)<'))?.[1] || '?')
      .replace(/&quot;/g,'"').replace(/&apos;/g,"'").replace(/&amp;/g,'&').replace(/[\r\n\t]/g,' ');
    // Same grouping as Salvia ListMenu::extractSystem, preserving CPS variants.
    const source = attr('sourcefile').replace(/\.[^.]+$/,'');
    const system = source.startsWith('capcom/d_') ? source.slice(9,13) : source.split('/')[0];
    if (attr('name')) rows.push([attr('name').toLowerCase(),field('manufacturer'),field('year'),
      system || '?',attr('cloneof')?'0':'1'].join('\t'));
  }
  if (!rows.length) throw Error(path);
  fs.writeFileSync(new URL('assets/db/'+platform+'.tsv',root),rows.sort().join('\n')+'\n');
  console.log(platform,rows.length);
}
