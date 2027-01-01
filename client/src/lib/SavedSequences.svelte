<script lang="ts">
  import {
    actions,
    currentSequence,
    isLoading,
    library,
    schedules,
    socket,
  } from "../stores.js";
  import { newId } from "../util/id.js";
  import { compileSequence } from "./actions.js";
  import Section from "./Section.svelte";

  // ID of the saved sequence being edited, if it still exists
  $: currentId = $library.find(({ id }) => id === $currentSequence.id)?.id;
  $: name = $currentSequence.name.trim();

  const send = (message: object) => {
    $socket.send(JSON.stringify(message));
    $isLoading = true;
  };

  const save = (id: string) => {
    send({
      command: "saveSequence",
      id,
      name,
      actions: $actions,
      sequence: compileSequence($actions),
    });
    $currentSequence = { id, name };
  };

  const load = (id: string) => send({ command: "loadSequence", id });

  const remove = (id: string, name: string) => {
    const isScheduled = $schedules.some(({ sequenceId }) => sequenceId === id);
    const question = isScheduled
      ? `Delete "${name}" and its schedules?`
      : `Delete "${name}"?`;
    if (confirm(question)) send({ command: "deleteSequence", id });
  };
</script>

<Section name="saved-sequences">
  <h2 slot="heading">Saved sequences</h2>
  {#each $library as sequence (sequence.id)}
    <div class="row">
      <span class:current={sequence.id === currentId}>{sequence.name}</span>
      <button on:click={() => load(sequence.id)}>Load</button>
      <button on:click={() => remove(sequence.id, sequence.name)}>
        Delete
      </button>
    </div>
  {:else}
    <p>No sequences saved on the ESP.</p>
  {/each}

  <label>
    <span>Name:</span>
    <input
      bind:value={$currentSequence.name}
      maxlength="32"
      placeholder="Sequence name"
    />
  </label>
  {#if currentId}
    <button
      class="inverse"
      disabled={!name}
      on:click={() => currentId && save(currentId)}>Save changes</button
    >
  {/if}
  <button class="inverse" disabled={!name} on:click={() => save(newId())}>
    {currentId ? "Save as new sequence" : "Save current sequence"}
  </button>
</Section>

<style>
  .row {
    display: flex;
    align-items: center;
    gap: 8px;
    background-color: var(--gray-90);
    padding: 10px 16px;
    border-radius: 8px;
    transition: background-color 0.2s;
  }

  .row span {
    flex: 1;
    overflow-wrap: anywhere;
  }

  .current {
    font-weight: bold;
  }
</style>
