// crypto.randomUUID() isn't available since the page isn't served over HTTPS
export const newId = () =>
  Array.from(crypto.getRandomValues(new Uint8Array(6)), (byte) =>
    byte.toString(16).padStart(2, "0")
  ).join("");
