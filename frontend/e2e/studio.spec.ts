import { test, expect } from '@playwright/test';

test.describe('C Minor Compiler Studio e2e', () => {
  test('loads workspace and analyzes via real API', async ({ page }) => {
    await page.goto('/');
    await expect(page.getByText('C Minor Compiler Studio')).toBeVisible();
    await expect(page.getByText('Toolchain live')).toBeVisible({ timeout: 30_000 });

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
    await expect(page.getByRole('table').first().locator('tbody tr').first()).toBeVisible({
      timeout: 15_000,
    });
    await expect(page.getByRole('table').first()).toContainText('IDENT');
  });

  test('Run opens Execution tab with program exit semantics', async ({ page }) => {
    await page.goto('/');
    await expect(page.getByText('Toolchain live')).toBeVisible({ timeout: 30_000 });

    const runResponse = page.waitForResponse(
      (r) => r.url().includes('/api/compiler/run') && r.request().method() === 'POST',
      { timeout: 90_000 },
    );
    await page.locator('button.toolbar-btn-run').click();
    const res = await runResponse;
    expect(res.ok()).toBeTruthy();
    const json = await res.json();
    expect(json.ok).toBeTruthy();
    expect(json.result.runtimeExit).toBe(0);

    const execTab = page.getByRole('button', { name: 'Execution' }).first();
    await expect(execTab).toHaveClass(/tab-chip-active/);
    await expect(page.getByText('Output console').first()).toBeVisible();
    await expect(page.getByText(/No standard output produced|no standard output/i).first()).toBeVisible();
    await expect(page.getByText('Program exit').first()).toBeVisible();
  });

  test('Compile failure surfaces diagnostics on Execution without fake run success', async ({ page }) => {
    await page.addInitScript(() => {
      localStorage.setItem('cminor-studio-draft', 'int main(void) { return 0\n');
    });
    await page.goto('/');
    await expect(page.getByText('Toolchain live')).toBeVisible({ timeout: 30_000 });

    const runResponse = page.waitForResponse(
      (r) => r.url().includes('/api/compiler/run') && r.request().method() === 'POST',
      { timeout: 60_000 },
    );
    await page.locator('button.toolbar-btn-run').click();
    const res = await runResponse;
    const json = await res.json();
    expect(json.ok).toBeFalsy();
    expect(json.result.status).toBe('compile_error');
    expect(json.result.execution).toBeNull();

    await expect(page.getByRole('button', { name: 'Execution' }).first()).toHaveClass(/tab-chip-active/);
    await expect(page.getByText(/Compilation failed/i).first()).toBeVisible();
  });
});
