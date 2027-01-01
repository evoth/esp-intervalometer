<script lang="ts">
  import { onDestroy } from "svelte";
  import {
    isLoading,
    library,
    schedules,
    socket,
    type Schedule,
  } from "../stores.js";
  import { newId } from "../util/id.js";
  import { formatDuration, formatTime } from "../util/time.js";
  import Section from "./Section.svelte";

  // Starting with Sunday, which is also the lowest bit of "days"
  const DAYS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
  const EVERY_DAY = 127;

  let sequenceId = "";
  let time = "21:00";
  let days = EVERY_DAY;

  // Choose the first one if nothing is chosen or it was deleted
  $: if (!$library.some(({ id }) => id === sequenceId))
    sequenceId = $library[0]?.id ?? "";

  let now = Date.now();
  const interval = setInterval(() => (now = Date.now()), 1000);
  onDestroy(() => clearInterval(interval));

  const send = (message: object) => {
    $socket.send(JSON.stringify(message));
    $isLoading = true;
  };

  const save = ({ id, sequenceId, minutes, days, enabled }: Schedule) =>
    send({ command: "saveSchedule", id, sequenceId, minutes, days, enabled });

  const add = () => {
    const [hours, minutes] = time.split(":").map(Number);
    save({
      id: newId(),
      sequenceId,
      minutes: hours * 60 + minutes,
      days,
      enabled: true,
    });
  };

  const remove = (id: string) => {
    if (confirm("Delete this schedule?"))
      send({ command: "deleteSchedule", id });
  };

  const getName = (sequences: typeof $library, id: string) =>
    sequences.find((sequence) => sequence.id === id)?.name ?? "";

  const describe = ({ days, minutes }: Schedule) => {
    const time = new Date(2000, 0, 1, 0, minutes).toLocaleTimeString(
      undefined,
      { hour: "numeric", minute: "2-digit" }
    );
    const names =
      days === EVERY_DAY
        ? "Every day"
        : DAYS.filter((_, i) => days & (1 << i)).join(", ");
    return `${names} at ${time}`;
  };

  const RESULTS: Record<string, string> = {
    started: "started",
    skipped: "skipped, since another sequence was running",
    failed: "failed, since the sequence couldn't be loaded",
  };
</script>

<Section name="schedules">
  <h2 slot="heading">Schedules</h2>
  {#each $schedules as schedule (schedule.id)}
    <div class="schedule">
      <strong>{getName($library, schedule.sequenceId)}</strong>
      <span>{describe(schedule)}</span>
      {#if !schedule.enabled}
        <span>Turned off</span>
      {:else if schedule.nextRun}
        <span>
          Next: {formatTime(new Date(schedule.nextRun * 1000))} (in {formatDuration(
            Math.max(Math.round(schedule.nextRun - now / 1000), 0)
          )})
        </span>
      {/if}
      {#if schedule.lastRun && schedule.lastResult}
        <span class:error={schedule.lastResult !== "started"}>
          Last: {formatTime(new Date(schedule.lastRun * 1000))} ({RESULTS[
            schedule.lastResult
          ] ?? schedule.lastResult})
        </span>
      {/if}
      <div class="buttons">
        <button
          on:click={() => save({ ...schedule, enabled: !schedule.enabled })}
        >
          {schedule.enabled ? "Turn off" : "Turn on"}
        </button>
        <button on:click={() => remove(schedule.id)}>Delete</button>
      </div>
    </div>
  {/each}

  {#if $library.length === 0}
    <p>Save a sequence first, then you can have it start on certain days.</p>
  {:else}
    <label>
      <span>Sequence:</span>
      <select bind:value={sequenceId}>
        {#each $library as { id, name } (id)}
          <option value={id}>{name}</option>
        {/each}
      </select>
    </label>
    <label>
      <span>Time:</span>
      <input type="time" bind:value={time} />
    </label>
    <div class="days" role="group" aria-label="Days">
      {#each DAYS as day, i}
        <button
          class:inverse={days & (1 << i)}
          aria-pressed={(days & (1 << i)) !== 0}
          on:click={() => (days ^= 1 << i)}>{day}</button
        >
      {/each}
    </div>
    <button
      class="inverse"
      disabled={!sequenceId || !time || !days}
      on:click={add}>Add schedule</button
    >
  {/if}
</Section>

<style>
  .schedule {
    display: flex;
    flex-direction: column;
    gap: 4px;
    background-color: var(--gray-90);
    padding: 10px 16px;
    border-radius: 8px;
    transition: background-color 0.2s;
    overflow-wrap: anywhere;
  }

  .buttons {
    display: flex;
    justify-content: flex-end;
    gap: 8px;
  }

  .days {
    display: flex;
    gap: 4px;
  }

  .days button {
    flex: 1;
    padding: 0.6em 0;
    font-size: 0.875rem;
  }

  .days button:not(.inverse) {
    background-color: var(--gray-90);
  }

  select {
    width: 100%;
    min-width: 0;
    border: 2px solid transparent;
    border-radius: 8px;
    padding: 0.6em;
    font: inherit;
    color: var(--gray-5);
    background-color: var(--gray-85);
  }
</style>
