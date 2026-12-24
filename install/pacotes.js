// SPDX-License-Identifier: GPL-3.0-only
// the four packages this page installs. A new version changes only this file (and release/).
export const V = '1.1', SHA = {
  'fm1-pt': '437098f7145fa8bd9ebee606a632083194ddda406cebc96fc0ce187c62f1e562',
  'fm1-en': '0f31e1ccf84e707347e7650655022e41e19eaf24cc826a7b14344854d8c028dc',
  'smk37-pt': '5427e43b70e9b83a8f954a2b45cbcc483ec4b3d029f3c5fe54521dee18045d7d',
  'smk37-en': 'c15adc2f269e6d11dc08b2d2abcf2c1db8b6632994f62fa1d7b1ff3f38fa769d',
};
const MODELO = { fm1: 'FM-1', smk37: 'SMK-37 Pro' };                              // what the device answers over USB
export const pacote = (ap, l) => ({ url: `release/rainfm-${V}-${ap}-${l}.fwsc`, product: MODELO[ap] + '_900', sha256: SHA[ap + '-' + l] });
