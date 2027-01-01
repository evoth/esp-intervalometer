import { get, writable } from "svelte/store";
import type { Action } from "./lib/actions";

export const isConnected = writable(false);
// The page can be opened from the ESP at different addresses, or from a computer
// during development
export const espIP = writable(
  ["localhost", "127.0.0.1", ""].includes(location.hostname)
    ? "192.168.4.1"
    : location.hostname
);
export const state = writable({
  statusCode: 0,
  statusMsg: "Page loaded.",
  sec: 0,
  ms: 0,
  clockIsSet: false,
  millis: 0,
  cameraConnected: false,
  cameraIP: "192.168.4.7",
  isRunning: false,
  isWaitingToStart: false,
  isStopping: false,
  timeUntilNext: 0,
  shutterIsPressed: false,
  actions: [] as Action[],
  actionIndex: 0,
  loops: [] as {
    startIndex: number;
    startTime: number;
    cycleTime: number;
    duration: number;
    repetitions: number;
    completedReps: number;
  }[],
});
export const isLoading = writable(false);
// Sequences saved on the ESP
export const library = writable<{ id: string; name: string }[]>([]);
// Times when saved sequences start repeatedly (see scheduler.h)
export type Schedule = {
  id: string;
  sequenceId: string;
  minutes: number;
  days: number;
  enabled: boolean;
  nextRun?: number;
  lastRun?: number;
  lastResult?: string | null;
};
export const schedules = writable<Schedule[]>([]);
// Wi-Fi network that the ESP joined, if any
export const wifi = writable({
  state: "off" as "off" | "connecting" | "connected" | "failed",
  error: "",
  ssid: "",
  isSaved: false,
  isScanning: false,
  networks: [] as { ssid: string; rssi: number }[] | null,
  ip: undefined as string | undefined,
  hostname: undefined as string | undefined,
});
// Saved sequence that is currently being edited, if any
export const currentSequence = writable<{ id?: string; name: string }>({
  name: "",
});
export const socket = writable<WebSocket>();
// Sends a command to the ESP, which always replies with its status
export const send = (command: string, fields: object = {}) => {
  get(socket).send(JSON.stringify({ command, ...fields }));
  isLoading.set(true);
};
export const actions = writable<Action[]>([
  {
    action: "Trigger shutter",
    fields: {},
    time: 0,
    timeMode: "from start",
  },
]);
