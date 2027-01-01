import type { Action } from "./actions";

export type Summary = {
  // Seconds, or Infinity if it repeats until stopped
  duration: number;
  shots: number;
  // Counted separately, since a bulb exposure takes two of them
  irTriggers: number;
};

// Works out what a sequence will do, following the same rules as the ESP (see
// intervalometer.cpp). Every cycle of a loop is the same, so they're multiplied
// rather than simulated one at a time.
export function summarize(actions: Action[]): Summary {
  let index = 0;

  // Summarizes one cycle, up to the matching "End loop" or end of the sequence
  const summarizeCycle = (): Summary => {
    const total: Summary = { duration: 0, shots: 0, irTriggers: 0 };

    while (index < actions.length) {
      const { action, fields, time, timeMode } = actions[index++];
      const offset = Math.max(Number(time) || 0, 0);
      // Actions that are already late run immediately
      total.duration =
        timeMode === "after previous"
          ? total.duration + offset
          : Math.max(total.duration, offset);

      if (action === "End loop") break;
      if (action === "Trigger shutter") total.shots++;
      if (action === "Control shutter" && fields.Action === "full_press")
        total.shots++;
      if (action === "Canon IR Trigger") total.irTriggers++;
      if (action === "Loop" && index < actions.length) {
        const cycle = summarizeCycle();
        const cycles = countCycles(
          cycle.duration,
          Number(fields.Duration) || 0,
          Number(fields.Repetitions) || 0
        );
        total.duration += multiply(cycle.duration, cycles);
        total.shots += multiply(cycle.shots, cycles);
        total.irTriggers += multiply(cycle.irTriggers, cycles);
        // Anything after an endless loop never runs
        if (cycles === Infinity) {
          total.duration = Infinity;
          break;
        }
      }
      if (total.duration === Infinity) break;
    }

    return total;
  };

  return summarizeCycle();
}

// The duration limit is only checked at the end of each cycle
function countCycles(cycle: number, duration: number, repetitions: number) {
  const byRepetitions = repetitions > 0 ? repetitions : Infinity;
  const byDuration =
    duration > 0 && cycle > 0 ? Math.ceil(duration / cycle) : Infinity;
  return Math.min(byRepetitions, byDuration);
}

// Avoids 0 * Infinity being NaN
const multiply = (a: number, b: number) => (a === 0 ? 0 : a * b);
