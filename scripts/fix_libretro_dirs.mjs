// 修正 Salvia.vcxproj 中链接器库目录的 libretro 相对路径：
// $(ProjectDir)libretro\<core>\...\Release  →  $(LJHRootDir)third_party\libretro\...
// include 宏里的 salvia 胶水目录 $(ProjectDir)libretro\libchdr\include 保持不变。
import fs from 'fs';

const f = 'src/salvia/Salvia.vcxproj';
let s = fs.readFileSync(f, 'utf8');

const GLUE = '$(ProjectDir)libretro\\libchdr\\include';
const GLUE2 = '$(ProjectDir)\\libretro\\libchdr\\include';
const PH = '___LJH_GLUE_LIBCHDR___';

const glue1 = s.split(GLUE).length - 1;
const glue2 = s.split(GLUE2).length - 1;
s = s.split(GLUE).join(PH).split(GLUE2).join(PH + '_2');

const n = s.split('$(ProjectDir)libretro\\').length - 1;
s = s.split('$(ProjectDir)libretro\\').join('$(LJHRootDir)third_party\\libretro\\');

s = s.split(PH).join(GLUE).split(PH + '_2').join(GLUE2);
fs.writeFileSync(f, s, 'utf8');
console.log(`glue kept: ${glue1 + glue2}, linker dirs fixed: ${n}`);