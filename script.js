const API_BASE = "http://localhost:18080";
const TOTAL_CAR_SLOTS = 30;
const TOTAL_BIKE_SLOTS = 30;

const nameInput = document.getElementById("name");
const vehicleInput = document.getElementById("vehicle");
const typeInput = document.getElementById("type");
const outputPanel = document.getElementById("outputPanel");
const clearOutputBtn = document.getElementById("clearOutputBtn");
const inputSection = document.getElementById("inputSection");
const backToTopBtn = document.getElementById("backToTopBtn");
const carSlotsGrid = document.getElementById("carSlotsGrid");
const bikeSlotsGrid = document.getElementById("bikeSlotsGrid");

function normalizeVehicle(vehicle) {
  return vehicle.replace(/\s+/g, "").toUpperCase();
}

function normalizeOwner(name) {
  return name.trim().replace(/\s+/g, " ");
}

function createSlotCard(slotLabel, vehicle, owner) {
  const card = document.createElement("div");
  card.className = `slot ${vehicle ? "occupied" : "empty"}`;
  card.innerHTML = `
    <div class="slot-title">${slotLabel}</div>
    <div class="slot-status">
      ${vehicle ? `${vehicle}<br>(${owner || "Unknown"})` : "Empty"}
    </div>
  `;
  return card;
}

function renderSlots(statusText) {
  const carOccupiedMap = new Map();
  const bikeOccupiedMap = new Map();
  const lines = statusText.split("\n");
  for (const line of lines) {
    const carMatch = line.match(/^Car\s+Slot\s+(\d+):\s+(EMPTY|OCCUPIED\s+\(([^|]+)\|([^)]+)\))$/i);
    if (carMatch) {
      const slot = Number(carMatch[1]);
      if (carMatch[2].toUpperCase().startsWith("OCCUPIED")) {
        carOccupiedMap.set(slot, {
          vehicle: (carMatch[3] || "").trim(),
          owner: (carMatch[4] || "").trim(),
        });
      }
      continue;
    }

    const bikeMatch = line.match(/^Bike\s+Slot\s+(\d+):\s+(EMPTY|OCCUPIED\s+\(([^|]+)\|([^)]+)\))$/i);
    if (bikeMatch) {
      const slot = Number(bikeMatch[1]);
      if (bikeMatch[2].toUpperCase().startsWith("OCCUPIED")) {
        bikeOccupiedMap.set(slot, {
          vehicle: (bikeMatch[3] || "").trim(),
          owner: (bikeMatch[4] || "").trim(),
        });
      }
    }
  }

  carSlotsGrid.innerHTML = "";
  bikeSlotsGrid.innerHTML = "";

  for (let i = 1; i <= TOTAL_CAR_SLOTS; i++) {
    const slotData = carOccupiedMap.get(i) || { vehicle: "", owner: "" };
    carSlotsGrid.appendChild(createSlotCard(`C${i}`, slotData.vehicle, slotData.owner));
  }

  for (let i = 1; i <= TOTAL_BIKE_SLOTS; i++) {
    const slotData = bikeOccupiedMap.get(i) || { vehicle: "", owner: "" };
    bikeSlotsGrid.appendChild(createSlotCard(`B${i}`, slotData.vehicle, slotData.owner));
  }
}

async function callApi(path) {
  const cleanPath = path.trim();
  const url = `${API_BASE}${cleanPath}`;
  console.log("Calling:", url);
  const response = await fetch(url);
  const text = await response.text();
  if (!response.ok) throw new Error(text || "Request failed.");
  return text;
}

function clearOutput() {
  outputPanel.textContent = "";
  inputSection.scrollIntoView({ behavior: "smooth", block: "start" });
}

function scrollOutputToTop() {
  window.scrollTo({ top: 0, behavior: "smooth" });
}

function formatOutputText(text) {
  return text
    .replace(/Car Parking \(/g, "\nCar Parking (")
    .replace(/Bike Parking \(/g, "\nBike Parking (")
    .replace(/\n{3,}/g, "\n\n")
    .trim();
}

function showOutput(text) {
  outputPanel.textContent = formatOutputText(text);
  scrollOutputToTop();
}

async function refreshStatus() {
  try {
    const statusText = await callApi("/status");
    renderSlots(statusText);
  } catch (error) {
    showOutput(`Status refresh failed: ${error.message}`);
  }
}

function getVehicleOrWarn() {
  const vehicle = normalizeVehicle(vehicleInput.value || "");
  if (!vehicle) {
    showOutput("Please enter a vehicle number.");
    vehicleInput.focus();
    return null;
  }
  return vehicle;
}

function getOwnerAndVehicleForPark() {
  const owner = normalizeOwner(nameInput.value || "");
  const vehicle = normalizeVehicle(vehicleInput.value || "");
  const type = (typeInput.value || "").toUpperCase();

  if (!owner) {
    showOutput("Please enter owner name.");
    nameInput.focus();
    return null;
  }
  if (!vehicle) {
    showOutput("Please enter vehicle number.");
    vehicleInput.focus();
    return null;
  }
  if (!type || (type !== "CAR" && type !== "BIKE")) {
    showOutput("Please select vehicle type (Car or Bike).");
    typeInput.focus();
    return null;
  }
  return { owner, vehicle, type };
}

document.getElementById("parkBtn").addEventListener("click", async () => {
  const input = getOwnerAndVehicleForPark();
  if (!input) return;
  clearOutput();
  try {
    const result = await callApi(
      `/park/${encodeURIComponent(input.owner)}/${encodeURIComponent(input.vehicle)}/${encodeURIComponent(input.type)}`
    );
    showOutput(result);
    await refreshStatus();
  } catch (error) {
    showOutput(error.message);
  }
});

document.getElementById("removeBtn").addEventListener("click", async () => {
  const vehicle = getVehicleOrWarn();
  if (!vehicle) return;
  clearOutput();
  try {
    const result = await callApi(`/remove/${encodeURIComponent(vehicle)}`);
    showOutput(result);
    await refreshStatus();
  } catch (error) {
    showOutput(error.message);
  }
});

document.getElementById("statusBtn").addEventListener("click", async () => {
  clearOutput();
  try {
    const result = await callApi("/status");
    showOutput(result);
    renderSlots(result);
  } catch (error) {
    showOutput(error.message);
  }
});

document.getElementById("findBtn").addEventListener("click", async () => {
  const vehicle = getVehicleOrWarn();
  if (!vehicle) return;
  clearOutput();
  try {
    const result = await callApi(`/find/${encodeURIComponent(vehicle)}`);
    showOutput(result);
  } catch (error) {
    showOutput(error.message);
  }
});

document.getElementById("reportBtn").addEventListener("click", async () => {
  const vehicle = getVehicleOrWarn();
  if (!vehicle) return;
  clearOutput();
  try {
    const result = await callApi(`/report/${encodeURIComponent(vehicle)}`);
    showOutput(result);
  } catch (error) {
    showOutput(error.message);
  }
});

clearOutputBtn.addEventListener("click", clearOutput);
backToTopBtn.addEventListener("click", () => {
  window.scrollTo({ top: 0, behavior: "smooth" });
});

refreshStatus();
