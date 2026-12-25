/**
 * BDMCS48SE -- theme.test.js
 * Verifies the shared ThemeManager controller: 11 families and light/dark polarity.
 */

import { describe, it, expect } from 'vitest';
import { THEME_FAMILIES } from '@abdsynths/shared/components';
import { createThemeController } from '../src/ui/theme.js';

describe('theme controller', () => {
  it('exposes the 20 shared theme families', () => {
    expect(THEME_FAMILIES.length).toBe(20);
    const ctrl = createThemeController({ defaultFamily: 'audiolab' });
    expect(ctrl.families.length).toBe(20);
    expect(ctrl.getFamily()).toBe('audiolab');
    ctrl.destroy();
  });

  it('switches family and polarity', () => {
    const ctrl = createThemeController({ defaultFamily: 'audiolab' });
    ctrl.setScheme('dark');
    expect(ctrl.getScheme()).toBe('dark');
    ctrl.setFamily('ms2000');
    expect(ctrl.getFamily()).toBe('ms2000');
    ctrl.toggleScheme();
    expect(ctrl.getScheme()).toBe('light');
    ctrl.destroy();
  });
});
