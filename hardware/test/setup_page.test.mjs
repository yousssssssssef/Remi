// The setup page works out the clock's time zone rule from the phone. Runs that code for several zones.
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import test from 'node:test';

const src = readFileSync(new URL('../firmware/Remi_Device/remote.cpp', import.meta.url), 'utf8');
const zone = src.match(/function zone\(\)\{[\s\S]*?(?=\ntry\{zone)/)[0];
const rule = tz => execFileSync(process.execPath, ['-e', `const o={};const $=i=>o[i]??={};${zone};zone();console.log(o.tz.value)`], { env: { ...process.env, TZ: tz } }).toString().trim();

for (const [tz, want] of [
  ['Africa/Cairo', 'EET-2EEST,M4.5.5/0,M10.5.4/24'],
  ['America/New_York', '<-05>5<-04>4,M3.2.0/2,M11.1.0/2'],
  ['Europe/Paris', '<+01>-1<+02>-2,M3.5.0/2,M10.5.0/3'],
  ['Australia/Sydney', '<+10>-10<+11>-11,M10.1.0/2,M4.1.0/3'],
  ['Asia/Kolkata', '<+0530>-5:30'],
]) test(tz, () => assert.equal(rule(tz), want));
