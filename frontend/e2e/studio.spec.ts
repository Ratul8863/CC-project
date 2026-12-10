import { test, expect } from '@playwright/test';

test.describe('C Minor Compiler Studio e2e', () => {
  test('loads workspace and analyzes via real API', async ({ page }) => {
    await page.goto('/');
    await expect(page.getByText('C Minor Compiler Studio')).toBeVisible();
    await expect(page.getByText('Toolchain connected')).toBeVisible({ timeout: 30_000 });

    const analyzeResponse = page.waitForResponse(
      (r) => r.url().includes('/api/compiler/analyze') && r.request().method() === 'POST',
      { timeout: 60_000 },
    );
    await page.getByRole('button', { name: 'Analyze' }).click();
    const res = await analyzeResponse;
    expect(res.ok()).toBeTruthy();
    const json = await res.json();
    expect(json.ok).toBeTruthy();
    expect(json.result.tokens.length).toBeGreaterThan(0);

    await page.getByRole('button', { name: 'Tokens' }).click();
    await expect(page.locator('tbody tr').first()).toBeVisible({ timeout: 15_000 });
    await expect(page.locator('tbody')).toContainText('IDENT');
  });
});
