import type { Action } from "./actions";

export type Summary = {
  // When it starts, in seconds since epoch. This is later than now if the first
  // action is at a certain time.
  start: number;
  // Seconds from then, or Infinity if it repeats until stopped
  duration: number;
  shots: number;
  // Counted separately, since a bulb exposure takes two of them
  irTriggers: number;
};

type Cycle = Omit<Summary, "start"> & {
  // Whether it depends on the date/time
  usesClock: boolean;
};

// Works out what a sequence will do if it's started at a certain time (seconds
// since epoch), following the same rules as the ESP (see intervalometer.cpp).
// Cycles of a loop are the same, so they're multiplied rather than simulated one
// at a time.
export function summarize(actions: Action[], now: number): Summary {
  let index = 0;

  // Summarizes one cycle, up to the matching "End loop" or end of the sequence
  const summarizeCycle = (start: number): Cycle => {
    const total = { duration: 0, shots: 0, irTriggers: 0, usesClock: false };
    const firstIndex = index;
    // Time that isn't part of "from start", since the cycle began with waiting
    let waited = 0;

    while (index < actions.length) {
      const isFirst = index === firstIndex;
      const { action, fields, time, timeMode } = actions[index++];
      const offset = Math.max(Number(time) || 0, 0);
      // Actions that are already late run immediately
      if (timeMode === "after previous") {
        total.duration += offset;
      } else if (timeMode === "at date/time") {
        total.duration = Math.max(total.duration, offset - start);
        total.usesClock = true;
        if (isFirst) waited = total.duration;
      } else {
        total.duration = Math.max(total.duration, waited + offset);
      }

      if (action === "End loop") break;
      if (action === "Trigger shutter") total.shots++;
      if (action === "Control shutter" && fields.Action === "full_press")
        total.shots++;
      if (action === "Canon IR Trigger") total.irTriggers++;
      if (action === "Loop" && index < actions.length) {
        const loopIndex = index;
        const loopStart = start + total.duration;
        const first = summarizeCycle(loopStart);
        let rest = first;
        if (first.usesClock) {
          // Only the first cycle has to wait for a date/time
          total.usesClock = true;
          index = loopIndex;
          rest = summarizeCycle(loopStart + first.duration);
        }
        const more =
          countCycles(
            first.duration,
            rest.duration,
            Number(fields.Duration) || 0,
            Number(fields.Repetitions) || 0
          ) - 1;
        total.duration += first.duration + multiply(rest.duration, more);
        total.shots += first.shots + multiply(rest.shots, more);
        total.irTriggers += first.irTriggers + multiply(rest.irTriggers, more);
        // Anything after an endless loop never runs
        if (more === Infinity) total.duration = Infinity;
      }
      if (total.duration === Infinity) break;
    }

    return total;
  };

  const start =
    actions[0]?.timeMode === "at date/time"
      ? Math.max(now, Number(actions[0].time) || 0)
      : now;
  const { duration, shots, irTriggers } = summarizeCycle(start);
  return { start, duration, shots, irTriggers };
}

// The duration limit is only checked at the end of each cycle
function countCycles(
  first: number,
  rest: number,
  duration: number,
  repetitions: number
) {
  const byRepetitions = repetitions > 0 ? repetitions : Infinity;
  let byDuration = Infinity;
  if (duration > 0) {
    if (first >= duration) byDuration = 1;
    else if (rest > 0) byDuration = 1 + Math.ceil((duration - first) / rest);
  }
  return Math.min(byRepetitions, byDuration);
}

// Avoids 0 * Infinity being NaN
const multiply = (a: number, b: number) => (a === 0 || b === 0 ? 0 : a * b);
