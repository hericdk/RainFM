// SPDX-License-Identifier: GPL-3.0-only
// the four packages this page installs. A new version changes only this file (and release/).
export const V = '1.21', SHA = {
  'fm1-pt': '929f90264c72644a3d1f4b68e024830e6060a7fa01a6494693e41d7df981157e',
  'fm1-en': '49c935da994e27e3dac66c4197c009e5a4344c1d364536ab3bc1f83ba0d4a506',
  'smk37-pt': '91e1e64b81c4854b076c657dd74601d7cbdee8c23456f6b9ef3ea929d1531e12',
  'smk37-en': '3c8ca6418fa89c5e613439927ea4d305d2131d08f76283ebee71acf5c4a707ee',
};
const MODELO = { fm1: 'FM-1', smk37: 'SMK-37 Pro' };                              // what the device answers over USB
export const pacote = (ap, l) => ({ url: `release/rainfm-${V}-${ap}-${l}.fwsc`, product: MODELO[ap] + '_900', sha256: SHA[ap + '-' + l] });
