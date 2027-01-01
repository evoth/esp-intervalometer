// Formats seconds like "2d 03h 00m 00s", "1h 05m 09s", or "4.5s". Decimals can
// always be shown to keep the text from jumping around during a countdown.
export function formatDuration(
  seconds: number,
  alwaysShowDecimals = false
): string {
  if (!isFinite(seconds)) return "unlimited";
  const tenths = Math.round(Math.max(seconds, 0) * 10) / 10;
  if (tenths < 60)
    return `${alwaysShowDecimals ? tenths.toFixed(1) : tenths}s`;

  const total = Math.round(seconds);
  const parts = [
    [Math.floor(total / 86400), "d"],
    [Math.floor(total / 3600) % 24, "h"],
    [Math.floor(total / 60) % 60, "m"],
    [total % 60, "s"],
  ] as const;
  const first = parts.findIndex(([value]) => value > 0);
  return parts
    .slice(first)
    .map(([value, unit], i) =>
      i === 0 ? `${value}${unit}` : `${String(value).padStart(2, "0")}${unit}`
    )
    .join(" ");
}

// Describes the local time zone for the ESP, including the next time it changes
// because of daylight saving time (if that's within a year)
export function getTimezone() {
  const getOffset = (time: number) => -new Date(time).getTimezoneOffset();
  const DAY = 24 * 60 * 60 * 1000;
  const now = Date.now();
  const utcOffset = getOffset(now);

  for (let end = now + DAY; end < now + 366 * DAY; end += DAY) {
    if (getOffset(end) === utcOffset) continue;
    // Narrow it down to the second
    let before = end - DAY;
    let after = end;
    while (after - before > 1000) {
      const middle = (before + after) / 2;
      if (getOffset(middle) === utcOffset) before = middle;
      else after = middle;
    }
    return {
      utcOffset,
      nextUTCOffset: getOffset(end),
      nextUTCOffsetTime: Math.round(after / 60000) * 60,
    };
  }
  return { utcOffset, nextUTCOffset: utcOffset, nextUTCOffsetTime: 0 };
}

// Formats a time, including the date if it isn't today
export function formatTime(date: Date, showSeconds = false): string {
  const isToday = date.toDateString() === new Date().toDateString();
  return date.toLocaleString(undefined, {
    ...(isToday ? {} : { weekday: "short", month: "short", day: "numeric" }),
    hour: "numeric",
    minute: "2-digit",
    ...(showSeconds ? { second: "2-digit" } : {}),
  });
}
