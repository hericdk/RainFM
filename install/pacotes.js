// SPDX-License-Identifier: GPL-3.0-only
// the four packages this page installs. A new version changes only this file (and release/).
export const V = '1.22', SHA = {
  'fm1-pt': 'f366d318e225d3e9fbf02e2db91c607824cafe19c0e34550c025d7d18a272be7',
  'fm1-en': 'dd0e86f5a95bc60e2b6ea8f5bbec3489decd4e276fd0e425521fe7ad949c2d7a',
  'smk37-pt': 'd5697c981e262e155333956e386d2c87157d41bfe626983b69dc563087e41f8d',
  'smk37-en': '35b816f39469d7dba6157b5cf1c40fc3519eede28f1548680c0405a257ebefc4',
};
const MODELO = { fm1: 'FM-1', smk37: 'SMK-37 Pro' };                              // what the device answers over USB
export const pacote = (ap, l) => ({ url: `release/rainfm-${V}-${ap}-${l}.fwsc`, product: MODELO[ap] + '_900', sha256: SHA[ap + '-' + l] });
