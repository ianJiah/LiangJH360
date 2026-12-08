// LiangJH360 目录重构：工程文件路径修正 + 根 sln 合并
// 用法: node scripts/migrate_fix.mjs  (在 LiangJH360-remake 根目录执行)
import fs from 'fs';
import path from 'path';

const ROOT = process.cwd();
const enc = 'utf8';
let log = [];
const rd = p => fs.readFileSync(p, enc);
const wr = (p, s) => { fs.writeFileSync(p, s, enc); log.push(`write ${p}`); };
const rep = (s, from, to, all = true) => {
  const n = s.split(from).length - 1;
  if (n === 0) log.push(`MISS: ${from}`);
  return all ? s.split(from).join(to) : s.replace(from, to);
};

// ============ 1. 自研三工程 ============
// 共同规则
function fixSelfProject(file, projObjName) {
  let s = rd(file);
  // 输出/中间目录统一到 build/bin 与 build/obj
  s = rep(s, '$(ProjectDir)..\\bin\\$(Configuration)\\$(Platform)\\',
             '$(SolutionDir)build\\bin\\$(Platform)\\$(Configuration)\\');
  s = rep(s, '$(ProjectDir)..\\obj\\', '$(SolutionDir)build\\obj\\');
  // 第三方库路径
  s = rep(s, '$(ProjectDir)..\\..\\libs\\', '$(SolutionDir)third_party\\libs\\');
  // 公共头
  s = rep(s, '$(ProjectDir)..\\common\\include', '$(SolutionDir)include\\liangjh');
  s = rep(s, '$(ProjectDir)include', '$(SolutionDir)include\\liangjh');
  // 源文件条目：cpp 与 vcxproj 同目录
  s = rep(s, 'Include="src\\', 'Include="');
  // Common 的头条目指向全局 include/liangjh
  s = rep(s, 'Include="include\\', 'Include="..\\..\\include\\liangjh\\');
  wr(file, s);
}
['src/common/LiangJH_Common.vcxproj',
 'src/frontend/LiangJH360.vcxproj',
 'src/corerunner/CoreRunner_NES.vcxproj'].forEach(f => fixSelfProject(path.join(ROOT, f)));

// ============ 2. Salvia 主工程 ============
let salvia = rd('src/salvia/Salvia.vcxproj');
// 宏：src 树内路径（vcxproj 已位于 src/salvia 内）
salvia = rep(salvia, '$(ProjectDir)\\src\\unzip', '$(ProjectDir)unzip');
salvia = rep(salvia, '$(ProjectDir)\\src\\libretro', '$(ProjectDir)libretro');
salvia = rep(salvia, '$(ProjectDir)\\src', '$(ProjectDir)');
salvia = rep(salvia, '$(ProjectDir)src', '$(ProjectDir)');
salvia = rep(salvia, '$(ProjectDir)liangjh\\common\\include', '$(SolutionDir)include\\liangjh');
salvia = rep(salvia, '$(ProjectDir)\\libs\\', '$(SolutionDir)third_party\\libs\\');
salvia = rep(salvia, '$(ProjectDir)libs\\', '$(SolutionDir)third_party\\libs\\');
// 裸 libs\（宏值开头或分号后），负向避免误伤已替换的 third_party\libs\
salvia = salvia.replace(/(^|[;>])libs\\/gm, '$1$(SolutionDir)third_party\\libs\\');
// 源码条目去 src\ 前缀
salvia = rep(salvia, 'Include="src\\', 'Include="');
// 条目中的第三方头文件路径
salvia = rep(salvia, 'Include="libs\\', 'Include="$(SolutionDir)third_party\\libs\\');
// 输出/中间目录
salvia = rep(salvia, '<BUILD_DIR>$(ProjectDir)build\\$(Configuration)\\$(Platform)\\</BUILD_DIR>',
                      '<BUILD_DIR>$(SolutionDir)build\\bin\\$(Platform)\\$(Configuration)\\</BUILD_DIR>');
salvia = rep(salvia, '<IntDir>$(BUILD_DIR)</IntDir>',
                      '<IntDir>$(SolutionDir)build\\obj\\Salvia\\$(Configuration)\\$(Platform)\\</IntDir>');
// PostBuildEvent 产物拷贝已无必要（OutDir 即运行时目录）
salvia = salvia.replace(/[ \t]*<PostBuildEvent>[\s\S]*?<\/PostBuildEvent>\r?\n/g, '');
wr('src/salvia/Salvia.vcxproj', salvia);

// filters 同步
let filters = rd('src/salvia/Salvia.vcxproj.filters');
filters = rep(filters, 'Include="src\\', 'Include="');
filters = rep(filters, 'Include="libs\\', 'Include="$(SolutionDir)third_party\\libs\\');
wr('src/salvia/Salvia.vcxproj.filters', filters);

// ============ 3. 根 sln 合并 ============
let sln = rd('LiangJH360.sln');
// 工程路径与显示名
sln = rep(sln, 'Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "LiangJH360", "LiangJH360.vcxproj", "{18DFBCD7-520F-4659-A7B3-75C102713C21}"',
              'Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "Salvia", "src\\salvia\\Salvia.vcxproj", "{18DFBCD7-520F-4659-A7B3-75C102713C21}"');
sln = sln.replace(/"libs\\/g, '"third_party\\libs\\');

// 解析全部解决方案配置
const cfgSec = sln.match(/GlobalSection\(SolutionConfigurationPlatforms\) = preSolution([\s\S]*?)EndGlobalSection/)[1];
const slnCfgs = [...cfgSec.matchAll(/\t\t(.+?) = .+/g)].map(m => m[1]);

// 自研三工程条目
const SELF = [
  { name: 'LiangJH_Common',   proj: 'src\\common\\LiangJH_Common.vcxproj',   guid: '{A1B2C3D4-0001-4E5F-8A9B-000000000001}' },
  { name: 'LiangJH360',       proj: 'src\\frontend\\LiangJH360.vcxproj',     guid: '{A1B2C3D4-0002-4E5F-8A9B-000000000002}' },
  { name: 'CoreRunner_NES',   proj: 'src\\corerunner\\CoreRunner_NES.vcxproj', guid: '{A1B2C3D4-0003-4E5F-8A9B-000000000003}' },
];
const projBlock = SELF.map(p =>
  `Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "${p.name}", "${p.proj}", "${p.guid}"\r\nEndProject\r\n`).join('');

// 插入到 Solution Items 工程之前
const siMark = /Project\("\{2150E333-8FDC-42A3-9474-1A3956D46DE8\}"/;
if (!siMark.test(sln)) throw new Error('Solution Items anchor not found');
sln = sln.replace(siMark, projBlock + 'Project("{2150E333-8FDC-42A3-9474-1A3956D46DE8}"');

// 为自研工程生成 ProjectConfigurationPlatforms 映射
const mapLines = [];
for (const cfg of slnCfgs) {
  const [base, platform] = cfg.split('|');
  if (!platform) continue;
  const projCfg = base.startsWith('Debug') ? 'Debug' : 'Release';
  for (const p of SELF) {
    mapLines.push(`\t\t${p.guid}.${cfg}.ActiveCfg = ${projCfg}|${platform}`);
    mapLines.push(`\t\t${p.guid}.${cfg}.Build.0 = ${projCfg}|${platform}`);
    if (platform === 'Xbox 360') mapLines.push(`\t\t${p.guid}.${cfg}.Deploy.0 = ${projCfg}|${platform}`);
  }
}
const mapEnd = sln.match(/GlobalSection\(ProjectConfigurationPlatforms\) = postSolution([\s\S]*?)EndGlobalSection/);
if (!mapEnd) throw new Error('ProjectConfigurationPlatforms not found');
sln = sln.replace(/GlobalSection\(ProjectConfigurationPlatforms\) = postSolution([\s\S]*?)EndGlobalSection/,
  `GlobalSection(ProjectConfigurationPlatforms) = postSolution${mapEnd[1]}\r\n${mapLines.join('\r\n')}\r\n\tEndGlobalSection`);
wr('LiangJH360.sln', sln);

console.log(`sln cfgs=${slnCfgs.length}, mapLines=${mapLines.length}`);
console.log(log.join('\n'));