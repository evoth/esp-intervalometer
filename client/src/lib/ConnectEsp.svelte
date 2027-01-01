<script lang="ts">
  import { onDestroy } from "svelte";
  import {
    actions,
    currentSequence,
    espIP,
    isConnected,
    isLoading,
    library,
    schedules,
    socket,
    state,
    wifi,
  } from "../stores.js";
  import { formatTime, getTimezone } from "../util/time.js";
  import { cleanActions } from "./actions.js";
  import Section from "./Section.svelte";
  let espIPInput = $espIP;
  let isConnecting: boolean | undefined;
  // Whether the user chose to disconnect
  let isDisconnected = false;

  let numUpdates = 0;

  // Difference between the ESP's clock and this device's clock
  let clockOffset = 0;
  let now = Date.now();
  const interval = setInterval(() => (now = Date.now()), 1000);
  onDestroy(() => clearInterval(interval));

  // The ESP doesn't keep time without power, so set its clock when connecting
  const setClock = () => {
    const time = Date.now();
    $socket.send(
      JSON.stringify({
        command: "setTime",
        sec: Math.floor(time / 1000),
        ms: time % 1000,
        ...getTimezone(),
      })
    );
  };

  let reconnectTimeout: number | undefined;
  onDestroy(() => clearTimeout(reconnectTimeout));

  const connect = () => {
    clearTimeout(reconnectTimeout);
    $espIP = espIPInput;
    $socket?.close();
    const newSocket = new WebSocket(`ws://${$espIP}:81`);
    $socket = newSocket;
    newSocket.addEventListener("message", (event) => {
      const stateJson = JSON.parse(event.data);
      if (stateJson.type === "library") {
        $library = stateJson.sequences;
        return;
      }
      if (stateJson.type === "schedules") {
        $schedules = stateJson.schedules;
        return;
      }
      if (stateJson.type === "wifi") {
        $wifi = stateJson;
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
      now = Date.now();
      clockOffset = stateJson.sec * 1000 + stateJson.ms - now;
      stateJson.actions = cleanActions(stateJson.actions);
      $state = stateJson;
      if (numUpdates == 1) $actions = $state.actions;
      $isLoading = false;
    });
    newSocket.addEventListener("open", () => {
      $isConnected = true;
      isConnecting = false;
      setClock();
    });
    newSocket.addEventListener("close", () => {
      // Ignore connections that were already replaced
      if ($socket !== newSocket) return;
      $isConnected = false;
      isConnecting = false;
      $isLoading = false;
      // The connection can drop for a moment (e.g. when the ESP joins a network)
      if (!isDisconnected) reconnectTimeout = setTimeout(connect, 3000);
    });
    isConnecting = true;
    isDisconnected = false;
  };

  const disconnect = () => {
    isDisconnected = true;
    clearTimeout(reconnectTimeout);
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
    {#if $state.clockIsSet}
      <p>ESP clock: {formatTime(new Date(now + clockOffset), true)}</p>
    {/if}
  {:else}
    <p class="error">Disconnected</p>
  {/if}
</Section>
