import { Choice, Toggle } from '../controls';
import type { EngineState } from '../engine';
import type { Translate } from '../model';
import { SECTIONS, type SectionId } from '../sections';

interface Props {
  section: SectionId;
  state: EngineState;
  get: (id: string) => number;
  set: (id: string, value: number) => void;
  t: Translate;
}

export function Section({ section, state, get, set, t }: Props) {
  const controls = SECTIONS.find((s) => s.id === section)?.controls ?? [];
  return (
    <>
      {controls.map((control) => {
        const disabled = state.settings[control.id]?.available === false;
        return (
          <div key={control.id}>
            {control.options ? (
              <Choice
                label={t(control.label)}
                value={get(control.id)}
                options={control.options.map((o) => ({ value: o.value, label: t(o.label) }))}
                onChange={(value) => set(control.id, value)}
                disabled={disabled}
              />
            ) : (
              <Toggle
                label={t(control.label)}
                checked={get(control.id) === control.on}
                onChange={(on) => set(control.id, on ? control.on : control.off)}
                disabled={disabled}
              />
            )}
            {disabled && <p className="hint">{t('notAvailable')}</p>}
          </div>
        );
      })}
    </>
  );
}
