const rotor1Element = document.getElementById("rotor1");
const rotor1IdxElement = document.getElementById("rotor1idx");
const rotor2Element = document.getElementById("rotor2");
const rotor2IdxElement = document.getElementById("rotor2idx");
const rotor3Element = document.getElementById("rotor3");
const rotor3IdxElement = document.getElementById("rotor3idx");
const plugboardElement = document.getElementById("plugboard");
const reflectorElement = document.getElementById("reflector");

const plaintextElement = document.getElementById("plaintext");
const outputElement = document.getElementById("ciphertext");
const outputDiv = document.getElementsByClassName("output")[0];

function populateRotorOptions() {
  const rotorOptions = [
    { value: 0, text: "Rotor I" },
    { value: 1, text: "Rotor II" },
    { value: 2, text: "Rotor III" },
    { value: 3, text: "Rotor IV" },
    { value: 4, text: "Rotor V" },
    { value: 5, text: "Rotor VI" },
    { value: 6, text: "Rotor VII" },
    { value: 7, text: "Rotor VIII" },
  ];

  // Left to right: I, II, III
  var i = 0;
  ["rotor1", "rotor2", "rotor3"].forEach((element) => {
    rotorOptions.forEach((option) => {
      const optionElement = document.createElement("option");
      optionElement.value = option.value;
      optionElement.textContent = option.text;
      document.getElementById(element).appendChild(optionElement);
    });
    document.getElementById(element).value = i++;
  });
}

function populateReflectorOptions() {
  const reflectorSelect = document.getElementById("reflector");
  const reflectorOptions = [
    { value: 0, text: "UKW-A" },
    { value: 1, text: "UKW-B" },
    { value: 2, text: "UKW-C" },
  ];

  reflectorOptions.forEach((option) => {
    const optionElement = document.createElement("option");
    optionElement.value = option.value;
    optionElement.textContent = option.text;
    reflectorSelect.appendChild(optionElement);
  });

  reflectorSelect.value = 1;
}

function sanitizeInput(input) {
  return input.toUpperCase().replace(/[^A-Z]/g, "");
}

/* Convert a rotor position letter to an index (0-25), or -1 if it is not a letter. */
function positionToIndex(value) {
  return /^[A-Za-z]$/.test(value) ? value.toUpperCase().charCodeAt(0) - 65 : -1;
}

function encrypt(event) {
  event.preventDefault();

  const enigma = enigmaAPI.initEnigma();
  const rotor1 = parseInt(rotor1Element.value);
  const rotor1Idx = positionToIndex(rotor1IdxElement.value);
  const rotor2 = parseInt(rotor2Element.value);
  const rotor2Idx = positionToIndex(rotor2IdxElement.value);
  const rotor3 = parseInt(rotor3Element.value);
  const rotor3Idx = positionToIndex(rotor3IdxElement.value);
  const reflector = parseInt(reflectorElement.value);
  const plugboard = plugboardElement.value;
  const plaintext = plaintextElement.value;

  // The form lists the rotors left to right, but slot 0 is the right-most rotor. Each setter
  // returns 0 on success.
  const failed =
    Module._enigma_set_rotor(enigma, rotor1, 2) ||
    Module._enigma_set_rotor_index(enigma, 2, rotor1Idx) ||
    Module._enigma_set_rotor(enigma, rotor2, 1) ||
    Module._enigma_set_rotor_index(enigma, 1, rotor2Idx) ||
    Module._enigma_set_rotor(enigma, rotor3, 0) ||
    Module._enigma_set_rotor_index(enigma, 0, rotor3Idx) ||
    Module._enigma_set_reflector(enigma, reflector) ||
    enigmaAPI.setPlugboard(enigma, sanitizeInput(plugboard)) ||
    Module._enigma_validate_config(enigma);

  let output;
  if (failed) {
    output =
      "Invalid settings: use three different rotors, a letter for each start position, " +
      "and plugboard pairs that do not repeat a letter.";
  } else {
    output = enigmaAPI.encodeString(enigma, sanitizeInput(plaintext));
    if (output === null) {
      output = "The message could not be encrypted.";
    } else if (output === "") {
      output = "Enter a message with at least one letter.";
    }
  }
  outputElement.value = output;
  outputDiv.style.visibility = "visible";
  enigmaAPI.freeEnigma(enigma);
}

populateRotorOptions();
populateReflectorOptions();

var form = document.getElementById("inputForm");
form.addEventListener("submit", encrypt);
