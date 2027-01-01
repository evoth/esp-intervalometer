<script lang="ts">
  // Seconds since epoch
  export let value: number;

  // The input uses local time, without a time zone
  const toInput = (sec: number) => {
    const date = new Date(sec * 1000);
    if (isNaN(date.getTime())) return "";
    return new Date(date.getTime() - date.getTimezoneOffset() * 60000)
      .toISOString()
      .slice(0, 19);
  };

  const onChange = (event: Event) => {
    const input = event.target as HTMLInputElement;
    const time = new Date(input.value).getTime();
    // Keep the previous time if it was cleared
    if (isNaN(time)) input.value = toInput(value);
    else value = time / 1000;
  };
</script>

<input
  type="datetime-local"
  step="1"
  value={toInput(value)}
  on:change={onChange}
  aria-label="Date and time"
/>
