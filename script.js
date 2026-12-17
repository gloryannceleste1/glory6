
import { initializeApp } from
"https://www.gstatic.com/firebasejs/12.7.0/firebase-app.js";

import {
  getDatabase,
  ref,
  onValue,
  set
} from
"https://www.gstatic.com/firebasejs/12.7.0/firebase-database.js";

import {
  getAuth,
  signInWithEmailAndPassword
} from
"https://www.gstatic.com/firebasejs/12.7.0/firebase-auth.js";

// =====================================
// GLORY FIREBASE CONFIGURATION
// =====================================

const firebaseConfig = {
  apiKey: "AIzaSyCLxmuu8NrYaIJEYzhej_sQ6t-gDxgP7Ac",
  authDomain: "glory-33a47.firebaseapp.com",
  databaseURL: "https://glory-33a47-default-rtdb.firebaseio.com",
  projectId: "glory-33a47",
  storageBucket: "glory-33a47.firebasestorage.app",
  messagingSenderId: "97773537330",
  appId: "1:97773537330:web:29f57d3b86e228e024142b",
  measurementId: "G-69MVDZ7L72"
};

// Use the Glory Firebase Authentication account.
const FIREBASE_EMAIL = "gloryannceleste1@gmail.com";

// Enter the current Firebase account password here.
const FIREBASE_PASSWORD = "Glory123@";

// =====================================
// INITIALIZE FIREBASE
// =====================================

const app = initializeApp(firebaseConfig);
const database = getDatabase(app);
const auth = getAuth(app);

// =====================================
// HTML ELEMENTS
// =====================================

const firebaseStatus = document.getElementById("firebaseStatus");
const currentTemperature = document.getElementById("currentTemperature");
const currentHumidity = document.getElementById("currentHumidity");

const relay1Button = document.getElementById("relay1Button");
const relay2Button = document.getElementById("relay2Button");

const relay1Status = document.getElementById("relay1Status");
const relay2Status = document.getElementById("relay2Status");
const relayMessage = document.getElementById("relayMessage");

const graphDate = document.getElementById("graphDate");
const historyDate = document.getElementById("historyDate");
const historyContent = document.getElementById("historyContent");
const toggleHistory = document.getElementById("toggleHistory");
const historyTableBody = document.getElementById("historyTableBody");
const recordCount = document.getElementById("recordCount");

// =====================================
// VARIABLES
// =====================================

let allSensorData = {};

let relay1State = false;
let relay2State = false;

let relay1Busy = false;
let relay2Busy = false;

let authenticated = false;
let sensorChart = null;

// =====================================
// STATUS
// =====================================

function setStatus(message, type) {
  firebaseStatus.textContent = message;
  firebaseStatus.className = "status " + type;
}

// =====================================
// RELAY DISPLAY
// =====================================

function updateRelayDisplay(state, status, button, busy) {
  status.textContent = state ? "ON" : "OFF";

  status.className =
    "relay-state " + (state ? "on" : "off");

  button.textContent =
    state ? "Turn OFF" : "Turn ON";

  button.disabled = !authenticated || busy;
}

function updateBothRelayDisplays() {
  updateRelayDisplay(
    relay1State,
    relay1Status,
    relay1Button,
    relay1Busy
  );

  updateRelayDisplay(
    relay2State,
    relay2Status,
    relay2Button,
    relay2Busy
  );
}

// =====================================
// SEND RELAY COMMAND
// =====================================

async function sendRelayCommand(name, newState) {
  if (!authenticated) {
    relayMessage.textContent = "Please wait for Firebase login.";
    return;
  }

  const isRelay1 = name === "LED1";

  if (isRelay1 ? relay1Busy : relay2Busy) return;

  if (isRelay1) {
    relay1Busy = true;
  } else {
    relay2Busy = true;
  }

  updateBothRelayDisplays();

  relayMessage.textContent =
    "Sending " + name + ": " + (newState ? "ON" : "OFF");

  try {
    await set(
      ref(database, "Relay_Control/" + name),
      newState
    );

    // The Relay_Control listener will update the display.
    relayMessage.textContent =
      name + " command successfully sent to Firebase.";

  } catch (error) {
    console.error("Relay command error:", error);

    relayMessage.textContent =
      "Relay command failed: " + error.message;

  } finally {
    if (isRelay1) {
      relay1Busy = false;
    } else {
      relay2Busy = false;
    }

    updateBothRelayDisplays();
  }
}

// =====================================
// RELAY BUTTON EVENTS
// =====================================

relay1Button.addEventListener("click", () => {
  sendRelayCommand("LED1", !relay1State);
});

relay2Button.addEventListener("click", () => {
  sendRelayCommand("LED2", !relay2State);
});

// =====================================
// RELAY CONTROL LISTENER
// Reads commands from Firebase
// =====================================

function startRelayControlListener() {
  onValue(
    ref(database, "Relay_Control"),

    snapshot => {
      const data = snapshot.val() || {};

      relay1State = data.LED1 === true;
      relay2State = data.LED2 === true;

      updateBothRelayDisplays();
    },

    error => {
      console.error("Relay control listener:", error);
      relayMessage.textContent =
        "Cannot read Relay_Control: " + error.message;
    }
  );
}

// =====================================
// RELAY STATUS LISTENER
// Reads actual ESP32 status
// =====================================

function startRelayStatusListener() {
  onValue(
    ref(database, "Relay_Status"),

    snapshot => {
      const data = snapshot.val() || {};

      const led1 = data.LED1 === true;
      const led2 = data.LED2 === true;

      console.log("ESP32 Relay Status:", data);

      if (led1 !== relay1State || led2 !== relay2State) {
        relayMessage.textContent =
          "Warning: ESP32 relay status does not match the command.";
      }
    },

    error => {
      console.error("Relay status error:", error);

      relayMessage.textContent =
        "Cannot read Relay_Status: " + error.message;
    }
  );
}

// =====================================
// SENSOR LISTENER
// =====================================

function startSensorListener() {
  onValue(
    ref(database, "ESP32_Data"),

    snapshot => {
      allSensorData = snapshot.val() || {};
      updateDashboard();

      setStatus("Firebase Connected", "connected");
    },

    error => {
      console.error("Sensor error:", error);

      setStatus(
        "Sensor Error: " + error.message,
        "disconnected"
      );
    }
  );
}

// =====================================
// DATE FUNCTIONS
// =====================================

function getDates() {
  return Object.keys(allSensorData)
    .filter(date =>
      allSensorData[date] &&
      typeof allSensorData[date] === "object"
    )
    .sort((a, b) => b.localeCompare(a));
}

function getReadings(date) {
  if (!date || !allSensorData[date]) return [];

  return Object.keys(allSensorData[date])
    .sort()
    .map(time => ({
      time,
      temperature: Number(
        allSensorData[date][time]?.temperature
      ),
      humidity: Number(
        allSensorData[date][time]?.humidity
      )
    }))
    .filter(item =>
      Number.isFinite(item.temperature) &&
      Number.isFinite(item.humidity)
    );
}

// =====================================
// DATE SELECTORS
// =====================================

function populateDates(element) {
  const previous = element.value;
  element.innerHTML = "";

  const dates = getDates();

  if (dates.length === 0) {
    const option = document.createElement("option");
    option.value = "";
    option.textContent = "No data available";
    element.appendChild(option);
    return;
  }

  dates.forEach(date => {
    const option = document.createElement("option");
    option.value = date;
    option.textContent = date;
    element.appendChild(option);
  });

  element.value = dates.includes(previous)
    ? previous
    : dates[0];
}

// =====================================
// CURRENT SENSOR READING
// =====================================

function updateCurrentReading() {
  const dates = getDates();

  for (const date of dates) {
    const readings = getReadings(date);

    if (readings.length > 0) {
      const latest = readings[readings.length - 1];

      currentTemperature.textContent =
        latest.temperature.toFixed(1) + " °C";

      currentHumidity.textContent =
        latest.humidity.toFixed(1) + " %";

      return;
    }
  }

  currentTemperature.textContent = "-- °C";
  currentHumidity.textContent = "-- %";
}

// =====================================
// SENSOR GRAPH
// =====================================

function updateChart() {
  if (typeof Chart === "undefined") return;

  const date = graphDate.value;
  const readings = getReadings(date);

  const ctx = document.getElementById("sensorChart");

  if (!ctx) return;

  if (sensorChart) sensorChart.destroy();

  sensorChart = new Chart(ctx, {
    type: "line",

    data: {
      labels: readings.map(item => item.time),

      datasets: [
        {
          label: "Temperature °C",
          data: readings.map(item => item.temperature),
          borderColor: "#344773",
          tension: 0.3
        },
        {
          label: "Humidity %",
          data: readings.map(item => item.humidity),
          borderColor: "#9b83b8",
          tension: 0.3
        }
      ]
    },

    options: {
      responsive: true,
      maintainAspectRatio: false
    }
  });
}

// =====================================
// SENSOR HISTORY
// =====================================

function updateHistory() {
  const readings = getReadings(historyDate.value);

  historyTableBody.innerHTML = "";

  recordCount.textContent =
    readings.length +
    (readings.length === 1 ? " record" : " records");

  if (readings.length === 0) {
    const row = document.createElement("tr");
    const cell = document.createElement("td");

    cell.colSpan = 3;
    cell.textContent = "No records available";

    row.appendChild(cell);
    historyTableBody.appendChild(row);
    return;
  }

  readings.slice().reverse().forEach(item => {
    const row = document.createElement("tr");

    const timeCell = document.createElement("td");
    const tempCell = document.createElement("td");
    const humidityCell = document.createElement("td");

    timeCell.textContent = item.time;
    tempCell.textContent = item.temperature.toFixed(1) + " °C";
    humidityCell.textContent = item.humidity.toFixed(1) + " %";

    row.appendChild(timeCell);
    row.appendChild(tempCell);
    row.appendChild(humidityCell);

    historyTableBody.appendChild(row);
  });
}

// =====================================
// UPDATE DASHBOARD
// =====================================

function updateDashboard() {
  populateDates(graphDate);
  populateDates(historyDate);

  updateCurrentReading();
  updateChart();
  updateHistory();
}

// =====================================
// DATE EVENTS
// =====================================

graphDate.addEventListener("change", () => {
  historyDate.value = graphDate.value;
  updateChart();
  updateHistory();
});

historyDate.addEventListener("change", () => {
  graphDate.value = historyDate.value;
  updateChart();
  updateHistory();
});

// =====================================
// SHOW / HIDE HISTORY
// =====================================

toggleHistory.addEventListener("click", () => {
  historyContent.classList.toggle("hidden");

  toggleHistory.textContent =
    historyContent.classList.contains("hidden")
      ? "Show History"
      : "Hide History";
});

// =====================================
// FIREBASE EMAIL/PASSWORD LOGIN
// =====================================

async function initializeDashboard() {
  setStatus("Signing in to Firebase...", "connecting");

  relay1Button.disabled = true;
  relay2Button.disabled = true;

  try {
    await signInWithEmailAndPassword(
      auth,
      FIREBASE_EMAIL,
      FIREBASE_PASSWORD
    );

    authenticated = true;

    setStatus("Firebase Connected", "connected");

    relayMessage.textContent =
      "Glory dashboard authenticated successfully.";

    updateBothRelayDisplays();

    startSensorListener();
    startRelayControlListener();
    startRelayStatusListener();

    console.log("GLORY DASHBOARD INITIALIZED");

  } catch (error) {
    console.error("Firebase login error:", error);

    authenticated = false;

    setStatus(
      "Firebase Login Error: " + error.message,
      "disconnected"
    );

    relayMessage.textContent =
      "Check Firebase email, password, and Authentication settings.";

    updateBothRelayDisplays();
  }
}

initializeDashboard();
