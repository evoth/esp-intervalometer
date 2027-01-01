<script lang="ts">
  import ConnectCamera from "./lib/ConnectCamera.svelte";
  import ConnectEsp from "./lib/ConnectEsp.svelte";
  import Intervalometer from "./lib/Intervalometer.svelte";
  import SavedSequences from "./lib/SavedSequences.svelte";
  import Schedules from "./lib/Schedules.svelte";
  import Sequence from "./lib/Sequence.svelte";
  import Shutter from "./lib/Shutter.svelte";
  import Status from "./lib/Status.svelte";
  import ThemeToggle from "./lib/ThemeToggle.svelte";
  import Wifi from "./lib/Wifi.svelte";
  import { isConnected } from "./stores.js";
</script>

<main>
  <div>
    <h1>ESP Intervalometer</h1>
    <ThemeToggle />
  </div>
  <Status />
  <ConnectEsp />
  {#if $isConnected}
    <ConnectCamera />
    <Intervalometer />
    <Sequence />
    <SavedSequences />
    <Schedules />
    <Shutter />
    <Wifi />
  {/if}
</main>

<style>
  div {
    display: flex;
    flex-direction: row;
    justify-content: space-between;
    column-gap: 8px;
  }

  main {
    display: flex;
    flex-direction: column;
    row-gap: 32px;
  }
</style>
