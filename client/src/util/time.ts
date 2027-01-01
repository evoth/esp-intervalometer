// Formats seconds like "2d 3h", "1h 05m 09s", or "4.5s"
export function formatDuration(seconds: number): string {
  if (!isFinite(seconds)) return "unlimited";
  const tenths = Math.round(Math.max(seconds, 0) * 10) / 10;
  if (tenths < 60) return `${tenths}s`;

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
