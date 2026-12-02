import type { Engine, Reply } from './engine';

export interface WebViewHost {
  postMessage(text: string): void;
  addEventListener(type: 'message', handler: (event: { data: unknown }) => void): void;
}

interface Waiting {
  resolve: (reply: Reply) => void;
  timer: ReturnType<typeof setTimeout>;
}

// Sends JSON lines to the WebView2 shell, which passes them to the engine.
export function createBridge(host: WebViewHost, timeoutMs = 15000): Engine {
  let nextId = 1;
  const waiting = new Map<number, Waiting>();

  host.addEventListener('message', ({ data }) => {
    if (typeof data !== 'string') return;
    let reply: Reply;
    try {
      reply = JSON.parse(data) as Reply;
    } catch {
      return;
    }
    const entry = waiting.get(reply.id as number);
    if (!entry) return;
    waiting.delete(reply.id as number);
    clearTimeout(entry.timer);
    entry.resolve(reply);
  });

  return {
    send(cmd, payload = {}) {
      const id = nextId++;
      return new Promise<Reply>((resolve, reject) => {
        const timer = setTimeout(() => {
          waiting.delete(id);
          reject(new Error('timeout'));
        }, cmd === 'pickWallpaper' ? 10 * 60 * 1000 : cmd === 'music' ? Math.max(timeoutMs, 40000) : timeoutMs);
        waiting.set(id, { resolve, timer });
        host.postMessage(JSON.stringify({ ...payload, id, cmd }));
      });
    },
  };
}
