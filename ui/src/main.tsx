import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from './App';
import { createBridge, type WebViewHost } from './bridge';
import type { Engine } from './engine';
import './styles.css';

const webview = (window as unknown as { chrome?: { webview?: WebViewHost } }).chrome?.webview;

async function pickEngine(): Promise<Engine> {
  if (webview) return createBridge(webview);
  if (import.meta.env.DEV) return (await import('./demoEngine')).createDemoEngine();
  return { send: () => Promise.reject(new Error('no shell')) };
}

const engine = await pickEngine();
createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <App engine={engine} systemLanguage={navigator.language} />
  </StrictMode>,
);
