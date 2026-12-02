// Fails when engine or shell code calls something that deletes, moves, writes the registry, or touches services,
// drivers or the boot setup without a reviewed reason on the same line: `// safety: <why this is fine>`.
// Usage: node scripts/safety-lint.mjs [--self-test]
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const TOKENS = [
  'DeleteFile', 'RemoveDirectory', 'remove_all', 'filesystem::remove', 'MoveFileEx', 'SHFileOperation',
  'IFileOperation', 'RegSetValueEx', 'RegSetKeyValue', 'RegCreateKeyEx', 'RegDeleteValue', 'RegDeleteKeyValue',
  'RegDeleteTree', 'RegDeleteKey', 'OpenSCManager', 'CreateService', 'ChangeServiceConfig', 'DeleteService',
  'ControlService', 'NtLoadDriver', 'bcdedit', 'powercfg', 'InitiateShutdown', 'ExitWindowsEx',
];
const REASON = /\/\/\s*safety:\s*\S/;

export function findProblems(text, file) {
  const problems = [];
  text.split(/\r?\n/).forEach((line, index) => {
    const code = line.replace(/\/\/.*$/, '');
    for (const token of TOKENS) {
      if (code.includes(token) && !REASON.test(line)) {
        problems.push(`${file}:${index + 1}: ${token} needs a "// safety:" reason`);
      }
    }
  });
  return problems;
}

function sources(dir) {
  const out = [];
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) {
      if (full.replaceAll('\\', '/').endsWith('engine/tests')) continue;  // tests may clean up their own keys
      out.push(...sources(full));
    } else if (/\.(cpp|h)$/.test(entry.name)) {
      out.push(full);
    }
  }
  return out;
}

function selfTest() {
  const flagged = findProblems('    DeleteFileW(p);', 'a.cpp');
  const passed = findProblems('    DeleteFileW(p);  // safety: own temp file', 'a.cpp');
  const comment = findProblems('// DeleteFileW is not used here', 'a.cpp');
  const ok = flagged.length === 1 && passed.length === 0 && comment.length === 0;
  console.log(ok ? 'self-test passed' : `self-test FAILED: ${JSON.stringify({ flagged, passed, comment })}`);
  return ok;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  if (process.argv.includes('--self-test')) process.exit(selfTest() ? 0 : 1);
  const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
  const problems = ['engine', 'shell'].flatMap((dir) =>
    sources(path.join(root, dir)).flatMap((file) =>
      findProblems(fs.readFileSync(file, 'utf8'), path.relative(root, file).replaceAll('\\', '/')),
    ),
  );
  for (const problem of problems) console.log(problem);
  console.log(problems.length === 0 ? 'safety check passed' : `${problems.length} unreviewed calls`);
  process.exit(problems.length === 0 ? 0 : 1);
}
