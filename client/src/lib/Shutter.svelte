<script lang="ts">
  import { isLoading, send, state } from "../stores.js";
  import Section from "./Section.svelte";
  let isUpdating: boolean | undefined;

  isLoading.subscribe((value) => (isUpdating = value && isUpdating));

  const run = (command: string, fields?: object) => {
    send(command, fields);
    isUpdating = true;
  };
</script>

<Section name="shutter">
  <h2 slot="heading">Shutter</h2>

  <button class="inverse" on:click={() => run("triggerShutter")}>
    Trigger shutter
  </button>
  {#if $state.shutterIsPressed}
    <button class="inverse" on:click={() => run("releaseShutter")}>
      Release shutter
    </button>
  {:else}
    <button class="inverse" on:click={() => run("pressShutter")}>
      Press shutter
    </button>
  {/if}
  <button class="inverse" on:click={() => run("triggerIR", { mode: "immediate" })}>
    Trigger IR release
  </button>
  <button class="inverse" on:click={() => run("triggerIR", { mode: "delayed" })}>
    Trigger IR release (2 s delay)
  </button>

  {#if isUpdating}
    <p>Loading...</p>
  {:else if $state.shutterIsPressed}
    <p>Shutter is pressed...</p>
  {:else}
    <p>Shutter is not pressed.</p>
  {/if}
</Section>
