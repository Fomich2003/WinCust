import { useEffect, useState } from 'react';
import { Choice } from '../controls';
import type { Account, Engine, InstalledApp } from '../engine';
import { type Language, LANGUAGES, translator } from '../model';

interface Props {
  engine: Engine;
  language: Language;
  onLanguage: (language: Language) => void;
  onDone: () => void;
}

type AppStatus = 'keep' | 'remove' | 'started' | 'failed';

export function Wizard({ engine, language, onLanguage, onDone }: Props) {
  const t = translator(language);
  const [step, setStep] = useState(1);
  const [apps, setApps] = useState<InstalledApp[]>([]);
  const [status, setStatus] = useState<Record<string, AppStatus>>({});
  const [accounts, setAccounts] = useState<Account[]>([]);
  const [account, setAccount] = useState('');

  useEffect(() => {
    let live = true;
    void (async () => {
      const [foundApps, foundAccounts] = await Promise.all([engine.send('installedApps'), engine.send('accounts')]);
      if (!live) return;
      if (foundApps.ok) setApps(foundApps.apps as InstalledApp[]);
      if (foundAccounts.ok) {
        const list = foundAccounts.accounts as Account[];
        setAccounts(list);
        setAccount(list.find((a) => a.current)?.name ?? '');
      }
    })().catch(() => undefined); // the main window reports an unreachable engine
    return () => {
      live = false;
    };
  }, [engine]);

  const uninstall = async (app: InstalledApp) => {
    const reply = await engine.send('uninstallApp', { app: app.id, confirm: true }).catch(() => ({ ok: false }));
    setStatus((s) => ({ ...s, [app.id]: reply.ok ? 'started' : 'failed' }));
  };

  const otherAccount = accounts.some((a) => a.name === account && !a.current);

  return (
    <div className="wizard">
      <header>
        <span>{t('step', { n: step })}</span>
        {step !== 2 && (
          <select
            aria-label={t('language')}
            value={language}
            onChange={(e) => onLanguage(e.target.value as Language)}
          >
            {LANGUAGES.map((l) => (
              <option key={l.code} value={l.code}>
                {l.name}
              </option>
            ))}
          </select>
        )}
      </header>

      {step === 1 && (
        <section>
          <h1>{t('wizardApps')}</h1>
          <p>{apps.length > 0 ? t('wizardAppsText') : t('wizardNoApps')}</p>
          {apps.map((app) => {
            const current = status[app.id] ?? 'keep';
            return (
              <div key={app.id} className="found-app">
                <Choice
                  label={`${app.name} ${app.version}`.trim()}
                  value={current === 'keep' ? 'keep' : 'remove'}
                  options={[
                    { value: 'keep', label: t('keep') },
                    { value: 'remove', label: t('remove') },
                  ]}
                  onChange={(value) => setStatus((s) => ({ ...s, [app.id]: value as AppStatus }))}
                />
                <p>{app.replaced ? t('replaced') : t('notReplaced')}</p>
                {current === 'remove' && (
                  <button type="button" onClick={() => void uninstall(app)}>
                    {t('startUninstaller')}
                  </button>
                )}
                {current === 'started' && <p role="status">{t('uninstallStarted')}</p>}
                {current === 'failed' && <p role="alert">{t('uninstallFailed')}</p>}
              </div>
            );
          })}
        </section>
      )}

      {step === 2 && (
        <section>
          <h1>{t('language')}</h1>
          <Choice
            label={t('language')}
            value={language}
            options={LANGUAGES.map((l) => ({ value: l.code, label: l.name }))}
            onChange={onLanguage}
          />
        </section>
      )}

      {step === 3 && (
        <section>
          <h1>{t('wizardUser')}</h1>
          <p>{t('wizardUserText')}</p>
          <Choice
            label={t('wizardUser')}
            value={account}
            options={accounts.map((a) => ({
              value: a.name,
              label: a.current ? t('currentAccount', { name: a.name }) : a.name,
            }))}
            onChange={setAccount}
          />
          {otherAccount && <p role="status">{t('otherAccount')}</p>}
        </section>
      )}

      <footer>
        <button type="button" disabled={step === 1} onClick={() => setStep(step - 1)}>
          {t('back')}
        </button>
        {step < 3 ? (
          <button type="button" className="primary" onClick={() => setStep(step + 1)}>
            {t('next')}
          </button>
        ) : (
          <button type="button" className="primary" disabled={otherAccount} onClick={onDone}>
            {t('openMain')}
          </button>
        )}
      </footer>
    </div>
  );
}
