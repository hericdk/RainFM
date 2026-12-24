// SPDX-License-Identifier: GPL-3.0-only
// the four packages this page installs. A new version changes only this file (and release/).
export const V = '1.2', SHA = {
  'fm1-pt': '42d87a871f2511f7db52cd42d76722f47506c9498325196ec4ef1526367819ef',
  'fm1-en': 'c467bdde65f11e7c73cbb26c4e403a3e411a679ff89469a86168092938084931',
  'smk37-pt': '9a6fe3bb69f2fe710547f6c9367d271327876ca67be0ced561baaeb393441c56',
  'smk37-en': 'd920d0e7b3cbab7af7d3c6d2b98874383b568d5e07c1ec9faaa88edef89b0c8d',
};
const MODELO = { fm1: 'FM-1', smk37: 'SMK-37 Pro' };                              // what the device answers over USB
export const pacote = (ap, l) => ({ url: `release/rainfm-${V}-${ap}-${l}.fwsc`, product: MODELO[ap] + '_900', sha256: SHA[ap + '-' + l] });
