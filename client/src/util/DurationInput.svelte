<script lang="ts">
  // Seconds
  export let value: number | string;

  // Whether to show all units instead of only seconds
  let isExpanded = false;

  const UNITS = [
    { suffix: "d", name: "days", seconds: 86400 },
    { suffix: "h", name: "hours", seconds: 3600 },
    { suffix: "m", name: "minutes", seconds: 60 },
    { suffix: "s", name: "seconds", seconds: 1 },
  ];

  // Use milliseconds to avoid rounding errors like 0.30000000000000004
  const toMs = (seconds: number | string | null) =>
    Math.round(Math.max(Number(seconds) || 0, 0) * 1000);

  const split = (value: number | string) => {
    let ms = toMs(value);
    return UNITS.map(({ seconds }) => {
      if (seconds === 1) return ms / 1000;
      const count = Math.floor(ms / (seconds * 1000));
      ms -= count * seconds * 1000;
      return count;
    });
  };

  let total: number | null = toMs(value) / 1000;
  let parts: (number | null)[] = split(value);
  let lastValue = value;
  $: if (value !== lastValue) {
    lastValue = value;
    total = toMs(value) / 1000;
    parts = split(value);
  }

  const updateFromTotal = () => {
    value = lastValue = toMs(total) / 1000;
  };

  const updateFromParts = () => {
    const ms = parts.reduce<number>(
      (sum, part, i) => sum + toMs((part ?? 0) * UNITS[i].seconds),
      0
    );
    value = lastValue = ms / 1000;
  };

  // Turn 90 seconds into 1 minute and 30 seconds, but not while typing
  const normalize = () => {
    total = toMs(value) / 1000;
    parts = split(value);
  };

  const toggle = () => {
    normalize();
    isExpanded = !isExpanded;
  };

  $: toggleTitle = isExpanded
    ? "Show only seconds"
    : "Show days, hours, and minutes";
</script>

<div class:expanded={isExpanded}>
  {#if isExpanded}
    {#each UNITS as { suffix, name }, i}
      <input
        type="number"
        min="0"
        step="any"
        inputmode="decimal"
        aria-label={name}
        bind:value={parts[i]}
        on:input={updateFromParts}
        on:change={normalize}
        on:focus={(event) => event.currentTarget.select()}
      />
      <span>{suffix}</span>
    {/each}
  {:else}
    <input
      type="number"
      min="0"
      step="any"
      inputmode="decimal"
      aria-label="seconds"
      bind:value={total}
      on:input={updateFromTotal}
      on:change={normalize}
    />
    <span>s</span>
  {/if}
  <button
    type="button"
    title={toggleTitle}
    aria-label={toggleTitle}
    aria-expanded={isExpanded}
    on:click={toggle}
  >
    <svg
      xmlns="http://www.w3.org/2000/svg"
      width="20"
      height="20"
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      stroke-width="2"
      stroke-linecap="round"
      stroke-linejoin="round"
      ><path
        d={isExpanded
          ? "M4 6l6 6-6 6M20 6l-6 6 6 6"
          : "M8 6l-6 6 6 6M16 6l6 6-6 6"}
      /></svg
    >
  </button>
</div>

<style>
  div {
    display: flex;
    flex: 1 1 9rem;
    align-items: center;
    gap: 4px;
    min-width: 0;
  }

  div.expanded {
    /* Move below the label if there isn't enough space */
    flex-basis: 15rem;
  }

  .expanded input {
    flex: 1;
    min-width: 0;
    padding: 0.6em 0.1em;
    text-align: center;
    appearance: textfield;
    -moz-appearance: textfield;
  }

  /* The arrows don't leave enough space for the number */
  .expanded input::-webkit-inner-spin-button,
  .expanded input::-webkit-outer-spin-button {
    -webkit-appearance: none;
    margin: 0;
  }

  /* Seconds can have decimals */
  .expanded input:last-of-type {
    flex: 1.4;
  }

  button {
    display: flex;
    flex-shrink: 0;
    padding: 4px;
    margin-right: -4px;
  }
</style>
