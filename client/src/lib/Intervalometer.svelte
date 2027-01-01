<script lang="ts">
  import { actions, isLoading, socket, state } from "../stores.js";
  import { onDestroy } from "svelte";
  import { formatDuration, formatTime } from "../util/time.js";
  import { compileSequence } from "./actions.js";
  import Section from "./Section.svelte";
  import { summarize } from "./summary.js";
  let isUpdating: boolean | undefined;

  isLoading.subscribe((value) => (isUpdating = value && isUpdating));

  let now = Date.now();
  const interval = setInterval(() => (now = Date.now()), 1000);
  onDestroy(() => clearInterval(interval));

  // Describes the running sequence, or otherwise the one being edited
  $: shownActions = $state.isRunning ? $state.actions : $actions;
  $: startTime = ($state.isRunning && $state.loops[0]?.startTime) || now;
  $: summary = summarize(shownActions, startTime / 1000);
  $: endTime = new Date((summary.start + summary.duration) * 1000);
  $: startsLater = summary.start * 1000 > now;
  $: hasPassed =
    !$state.isRunning &&
    shownActions.some(
      ({ time, timeMode }) => timeMode === "at date/time" && time * 1000 < now
    );

  const plural = (count: number, noun: string) =>
    `${count.toLocaleString()} ${noun}${count === 1 ? "" : "s"}`;
  $: counts = [
    summary.shots && plural(summary.shots, "shot"),
    summary.irTriggers && plural(summary.irTriggers, "IR trigger"),
  ].filter(Boolean);

  const start = () => {
    $socket.send(
      JSON.stringify({
        command: "start",
        sequence: compileSequence($actions),
        actions: $actions,
      })
    );
    isUpdating = $isLoading = true;
  };

  const stop = () => {
    $socket.send(JSON.stringify({ command: "stop" }));
    isUpdating = $isLoading = true;
  };
</script>

<Section name="intervalometer">
  <h2 slot="heading">Intervalometer</h2>
  {#if $state.isStopping}
    <button class="inverse" on:click={stop}> Stop immediately </button>
  {:else if $state.isRunning}
    <button class="inverse" on:click={stop}> Stop </button>
  {:else}
    <!-- TODO: Add some basic validation -->
    <button class="inverse" on:click={start}> Start </button>
  {/if}

  {#if isUpdating}
    <p>Loading...</p>
  {:else if $state.isStopping}
    <p>Intervalometer stopping after last action...</p>
  {:else if $state.isWaitingToStart}
    <p>Waiting for the start time...</p>
  {:else if $state.isRunning}
    <p>Intervalometer running...</p>
  {:else}
    <p>Intervalometer stopped.</p>
  {/if}

  {#if hasPassed}
    <p class="warning">
      The sequence has a date/time that already passed, so that action won't wait.
    </p>
  {/if}
  {#if startsLater}
    <p>
      {$state.isRunning ? "Starts" : "Would start"} at {formatTime(
        new Date(summary.start * 1000),
        true
      )} (in {formatDuration(Math.round(summary.start - now / 1000))})
    </p>
  {/if}
  {#if summary.duration === Infinity}
    <p>Repeats until stopped.</p>
  {:else}
    <p>
      Total time: {formatDuration(summary.duration)}{#if counts.length}
        &nbsp;({counts.join(", ")}){/if}
    </p>
    <p>
      {$state.isRunning ? "Finishes" : "Would finish"} around {formatTime(
        endTime
      )}
    </p>
  {/if}
</Section>
