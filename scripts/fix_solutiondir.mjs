// 给四个 vcxproj 的 Microsoft.Cpp.props 导入后插入 SolutionDir 默认值
// 保证脱离 sln 单独构建 vcxproj 时 $(SolutionDir) 仍有效
import fs from 'fs';

const ANCHOR = '<Import Project="$(VCTargetsPath)\\Microsoft.Cpp.props" />';
const INSERT = [
  '  <PropertyGroup>',
  '    <SolutionDir Condition="\'$(SolutionDir)\' == \'\' or \'$(SolutionDir)\' == \'*Undefined*\'">$(MSBuildThisFileDirectory)..\\..\\</SolutionDir>',
  '  </PropertyGroup>',
].join('\r\n');

const files = [
  'src/common/LiangJH_Common.vcxproj',
  'src/frontend/LiangJH360.vcxproj',
  'src/corerunner/CoreRunner_NES.vcxproj',
  'src/salvia/Salvia.vcxproj',
];
for (const f of files) {
  let s = fs.readFileSync(f, 'utf8');
  if (s.includes('MSBuildThisFileDirectory)..\\..\\')) { console.log('skip', f); continue; }
  if (!s.includes(ANCHOR)) throw new Error('anchor not found: ' + f);
  s = s.replace(ANCHOR, ANCHOR + '\r\n' + INSERT);
  fs.writeFileSync(f, s, 'utf8');
  console.log('patched', f);
}