import type { Translate } from './model';

interface Props {
  onCreate: () => void;
  onSkip: () => void;
  t: Translate;
}

// Shown once, before the first change WinCust makes to Windows. Never blocks: either answer is final.
export function RestoreOffer({ onCreate, onSkip, t }: Props) {
  return (
    <div className="offer-backdrop">
      <div role="dialog" aria-modal="true" aria-labelledby="restore-offer-title" className="offer">
        <h2 id="restore-offer-title">{t('restorePointTitle')}</h2>
        <p>{t('restoreOfferText')}</p>
        <p className="hint">{t('restorePointText')}</p>
        <div className="row-buttons">
          <button type="button" className="primary" onClick={onCreate}>
            {t('restoreOfferCreate')}
          </button>
          <button type="button" onClick={onSkip}>
            {t('restoreOfferSkip')}
          </button>
        </div>
      </div>
    </div>
  );
}
