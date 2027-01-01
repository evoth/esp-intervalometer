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
  $: summary = summarize($state.isRunning ? $state.actions : $actions);
  $: startTime = ($state.isRunning && $state.loops[0]?.startTime) || now;
  $: endTime = new Date(startTime + summary.duration * 1000);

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
  {:else if $state.isRunning}
    <p>Intervalometer running...</p>
  {:else}
    <p>Intervalometer stopped.</p>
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
