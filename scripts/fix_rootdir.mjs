// SolutionDir 是 MSBuild 全局属性（单独构建 vcxproj 时被注入为项目目录，项目内无法覆盖）。
// 改用自定义属性 LJHRootDir 推导仓库根目录，两种构建场景（sln / 单 vcxproj）都稳定。
import fs from 'fs';

const OLD_GROUP = [
  '  <PropertyGroup>',
  "    <SolutionDir Condition=\"'$(SolutionDir)' == '' or '$(SolutionDir)' == '*Undefined*'\">$(MSBuildThisFileDirectory)..\\..\\</SolutionDir>",
  '  </PropertyGroup>',
].join('\r\n');
const NEW_GROUP = [
  '  <PropertyGroup>',
  "    <LJHRootDir Condition=\"'$(LJHRootDir)' == ''\">$(MSBuildThisFileDirectory)..\\..\\</LJHRootDir>",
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
  if (s.includes(OLD_GROUP)) s = s.replace(OLD_GROUP, NEW_GROUP);
  const n = s.split('$(SolutionDir)').length - 1;
  s = s.split('$(SolutionDir)').join('$(LJHRootDir)');
  fs.writeFileSync(f, s, 'utf8');
  console.log('patched', f, 'solutionDir refs:', n);
}