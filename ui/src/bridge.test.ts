import { expect, test, vi } from 'vitest';
import { createBridge, type WebViewHost } from './bridge';

function host() {
  let listener: (event: { data: unknown }) => void = () => undefined;
  const posted: string[] = [];
  const webview: WebViewHost = {
    postMessage: (text) => void posted.push(text),
    addEventListener: (_type, handler) => {
      listener = handler;
    },
  };
  return { webview, posted, reply: (data: unknown) => listener({ data }) };
}

test('replies reach the request with the same id, in any order', async () => {
  const h = host();
  const engine = createBridge(h.webview);
  const first = engine.send('getState');
  const second = engine.send('apply', { values: { 'theme.apps': 0 } });
  const [a, b] = h.posted.map((text) => JSON.parse(text));
  expect(a.cmd).toBe('getState');
  expect(b).toMatchObject({ cmd: 'apply', values: { 'theme.apps': 0 } });
  h.reply(JSON.stringify({ id: b.id, ok: false, error: 'pending' }));
  h.reply(JSON.stringify({ id: a.id, ok: true }));
  expect((await first).ok).toBe(true);
  expect((await second).error).toBe('pending');
});

test('a payload cannot replace the id or the command', () => {
  const h = host();
  void createBridge(h.webview).send('getState', { id: 99, cmd: 'restoreAll' }).catch(() => undefined);
  const message = JSON.parse(h.posted[0]!);
  expect(message.cmd).toBe('getState');
  expect(message.id).not.toBe(99);
});

test('garbage and unknown ids are ignored', async () => {
  const h = host();
  const request = createBridge(h.webview).send('getState');
  h.reply('not json');
  h.reply(5);
  h.reply(JSON.stringify({ id: 12345, ok: true }));
  h.reply(JSON.stringify({ id: JSON.parse(h.posted[0]!).id, ok: true }));
  expect((await request).ok).toBe(true);
});

test('a request without a reply fails after the timeout', async () => {
  vi.useFakeTimers();
  const request = createBridge(host().webview, 1000).send('getState');
  const failed = expect(request).rejects.toThrow('timeout');
  await vi.advanceTimersByTimeAsync(1000);
  await failed;
  vi.useRealTimers();
});
