<script lang="ts">
  // Seconds
  export let value: number | string;

  const UNITS = [
    { suffix: "d", name: "days", seconds: 86400 },
    { suffix: "h", name: "hours", seconds: 3600 },
    { suffix: "m", name: "minutes", seconds: 60 },
    { suffix: "s", name: "seconds", seconds: 1 },
  ];

  const split = (value: number | string) => {
    // Use milliseconds to avoid rounding errors like 0.30000000000000004
    let ms = Math.round(Math.max(Number(value) || 0, 0) * 1000);
    return UNITS.map(({ seconds }) => {
      if (seconds === 1) return ms / 1000;
      const count = Math.floor(ms / (seconds * 1000));
      ms -= count * seconds * 1000;
      return count;
    });
  };

  let parts: (number | null)[] = split(value);
  let lastValue = value;
  $: if (value !== lastValue) {
    lastValue = value;
    parts = split(value);
  }

  const update = () => {
    const ms = parts.reduce<number>(
      (sum, part, i) =>
        sum + Math.round(Math.max(part ?? 0, 0) * UNITS[i].seconds * 1000),
      0
    );
    value = lastValue = ms / 1000;
  };

  // Turn 90 seconds into 1 minute and 30 seconds, but not while typing
  const normalize = () => (parts = split(value));
</script>

<div>
  {#each UNITS as { suffix, name }, i}
    <input
      type="number"
      min="0"
      step="any"
      inputmode="decimal"
      aria-label={name}
      bind:value={parts[i]}
      on:input={update}
      on:change={normalize}
      on:focus={(event) => event.currentTarget.select()}
    />
    <span>{suffix}</span>
  {/each}
</div>

<style>
  div {
    display: flex;
    /* Move below the label if there isn't enough space */
    flex: 1 1 11rem;
    align-items: center;
    gap: 4px;
    min-width: 0;
  }

  input {
    flex: 1;
    min-width: 0;
    padding: 0.6em 0.3em;
    text-align: center;
    appearance: textfield;
    -moz-appearance: textfield;
  }

  /* The arrows don't leave enough space for the number */
  input::-webkit-inner-spin-button,
  input::-webkit-outer-spin-button {
    -webkit-appearance: none;
    margin: 0;
  }

  /* Seconds can have decimals */
  input:last-of-type {
    flex: 1.4;
  }
</style>
