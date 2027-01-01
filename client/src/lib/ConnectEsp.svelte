<script lang="ts">
  import {
    actions,
    currentSequence,
    espIP,
    isConnected,
    isLoading,
    library,
    socket,
    state,
  } from "../stores.js";
  import { cleanActions } from "./actions.js";
  import Section from "./Section.svelte";
  let espIPInput = $espIP;
  let isConnecting: boolean | undefined;

  let numUpdates = 0;

  const connect = () => {
    $espIP = espIPInput;
    $socket?.close();
    $socket = new WebSocket(`ws://${$espIP}:81`);
    $socket.addEventListener("message", (event) => {
      const stateJson = JSON.parse(event.data);
      if (stateJson.type === "library") {
        $library = stateJson.sequences;
        return;
      }
      if (stateJson.type === "sequence") {
        $actions = cleanActions(stateJson.actions);
        $currentSequence = { id: stateJson.id, name: stateJson.name };
        return;
      }
      numUpdates++;
      for (const loop of stateJson.loops) {
        const now = Date.now();
        loop.startTime = now - (stateJson.millis - loop.startTime);
        loop.cycleTime = now - (stateJson.millis - loop.cycleTime);
      }
      stateJson.actions = cleanActions(stateJson.actions);
      $state = stateJson;
      if (numUpdates == 1) $actions = $state.actions;
      $isLoading = false;
    });
    $socket.addEventListener("open", (event) => {
      $isConnected = true;
      isConnecting = false;
    });
    $socket.addEventListener("close", (event) => {
      $isConnected = false;
      isConnecting = false;
    });
    isConnecting = true;
  };

  const disconnect = () => {
    $socket?.close();
  };

  connect();
</script>

<Section name="connect-esp">
  <h2 slot="heading">Connect to ESP</h2>
  <label>
    <span>IP address:</span>
    <input bind:value={espIPInput} placeholder="ESP IP address" />
  </label>
  {#if !$isConnected || espIPInput != $espIP}
    <button class="inverse" on:click={connect}> Connect </button>
  {:else}
    <button class="inverse" on:click={disconnect}> Disconnect </button>
  {/if}
  {#if isConnecting}
    <p>Connecting...</p>
  {:else if $isConnected}
    <p class="success">Connected to {$espIP}</p>
  {:else}
    <p class="error">Disconnected</p>
  {/if}
</Section>
