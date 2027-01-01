<script lang="ts">
  import { isLoading, socket, state, wifi } from "../stores.js";
  import Section from "./Section.svelte";

  let ssid = "";
  let password = "";

  $: isBusy =
    ($state.isRunning && !$state.isWaitingToStart) ||
    $wifi.isScanning || $wifi.state === "connecting";

  const send = (message: object) => {
    $socket.send(JSON.stringify(message));
    $isLoading = true;
  };

  const join = () => {
    send({ command: "joinWifi", ssid, password });
    password = "";
  };

  const forget = () => {
    if (confirm(`Forget "${$wifi.ssid}"?`)) send({ command: "forgetWifi" });
  };
</script>

<Section name="wifi">
  <h2 slot="heading">Wi-Fi network</h2>
  {#if $wifi.state === "connected"}
    <p class="success">Joined {$wifi.ssid}</p>
    <p>
      From that network, open this page at:
      <a href={`http://${$wifi.hostname}`}>{$wifi.hostname}</a>
      or
      <a href={`http://${$wifi.ip}`}>{$wifi.ip}</a>
    </p>
  {:else if $wifi.state === "connecting"}
    <p>Joining {$wifi.ssid}...</p>
  {:else if $wifi.state === "off"}
    <p>
      The ESP can join your Wi-Fi network in addition to hosting its own, so that
      you can open this page from either one.
    </p>
  {/if}
  {#if $wifi.error}
    <p class="error">{$wifi.error}</p>
  {/if}
  {#if $wifi.state === "failed" && $wifi.isSaved}
    <p>Trying again every 5 minutes while no sequence is running.</p>
  {/if}

  {#each $wifi.networks ?? [] as network (network.ssid)}
    <button
      class="network"
      class:current={network.ssid === ssid}
      on:click={() => (ssid = network.ssid)}
    >
      <span>{network.ssid}</span>
      <span>{network.rssi} dBm</span>
    </button>
  {/each}
  <button
    class="inverse"
    disabled={isBusy}
    on:click={() => send({ command: "scanWifi" })}
  >
    {$wifi.isScanning ? "Searching..." : "Search for networks"}
  </button>

  <label>
    <span>Name:</span>
    <input bind:value={ssid} maxlength="32" placeholder="Network name" />
  </label>
  <label>
    <span>Password:</span>
    <input
      type="password"
      autocomplete="off"
      bind:value={password}
      maxlength="64"
      placeholder="Network password"
    />
  </label>
  <button class="inverse" disabled={isBusy || !ssid} on:click={join}>
    Join network
  </button>
  {#if $wifi.isSaved}
    <button class="inverse" on:click={forget}>Forget {$wifi.ssid}</button>
  {/if}
  {#if $state.isRunning && !$state.isWaitingToStart}
    <p>Networks can't be changed while a sequence is running.</p>
  {/if}
</Section>

<style>
  .network {
    display: flex;
    justify-content: space-between;
    gap: 16px;
    text-align: left;
    background-color: var(--gray-90);
    padding: 10px 16px;
  }

  .network span:first-child {
    overflow-wrap: anywhere;
  }

  .network span:last-child {
    flex-shrink: 0;
    font-weight: normal;
  }

  .current {
    outline: 2px solid var(--gray-50);
  }
</style>
