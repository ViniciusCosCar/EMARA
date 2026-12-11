// map and pos. init.
var pos = L.latLng(40.179479762376175, -8.418097439674227);
var map = L.map("map").setView(pos, 13);

L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
  maxZoom: 19,
  attribution:
    '&copy; <a href="http://www.openstreetmap.org/copyright">OpenStreetMap</a>',
}).addTo(map);

var marker = L.marker(pos).addTo(map);
var popup = L.popup();

var trajectoryWaypoints = [pos];
var trajectoryPolyline = L.polyline([pos], { color: "red" }).addTo(map);

var historyWaypoints = [pos];
var historyPolyline = L.polyline([pos], { color: "grey" }).addTo(map);

function clearTrajectory() {
  trajectoryWaypoints = [pos];
  trajectoryPolyline.setLatLngs([pos]);
}
function clearHistory() {
  historyWaypoints = [pos];
  historyPolyline.setLatLngs([pos]);
}

// history table
function updateHistoryTable() {
  const tbody = document.querySelector("#historyTableBody");

  // clear previous contents
  tbody.innerHTML = "";

  // display newest positions first
  historyWaypoints
    .slice()
    .reverse()
    .forEach((point, index) => {
      const row = document.createElement("tr");

      row.innerHTML = `
            <td>${historyWaypoints.length - index}</td>
            <td>${point.lat.toFixed(7)}</td>
            <td>${point.lng.toFixed(7)}</td>
        `;

      // center map when clicking a position
      row.addEventListener("click", () => {
        map.setView(point);
        marker.setLatLng(point);
      });

      tbody.appendChild(row);
    });
}

// update history waypoints
function updateHistory(newPos) {
  pos = newPos;
  historyWaypoints.push(newPos);
  historyPolyline.addLatLng(newPos);

  marker.setLatLng(newPos);
  map.setView(newPos);

  updateHistoryTable();

  console.log(`now at these coordinates: ${newPos}`);
}

// download history
function downloadHistoryCSV() {
  const headers = ["Position", "Latitude", "Longitude"];

  const rows = historyWaypoints.map((point, index) => [
    index + 1,
    point.lat.toFixed(7),
    point.lng.toFixed(7),
  ]);

  const csvContent = [headers, ...rows].map((row) => row.join(",")).join("\n");

  const blob = new Blob([csvContent], {
    type: "text/csv;charset=utf-8;",
  });

  const url = URL.createObjectURL(blob);
  const link = document.createElement("a");

  link.href = url;
  link.download = `position_history_${new Date()
    .toISOString()
    .replace(/[:.]/g, "-")}.csv`;

  document.body.appendChild(link);
  link.click();
  document.body.removeChild(link);

  URL.revokeObjectURL(url);
}

// "click on map" callback
map.on("click", (e) => {
  // notify the user, update trajectories array, update drawn polyline
  popup.setLatLng(e.latlng).setContent(e.latlng.toString()).openOn(map);
  trajectoryWaypoints.push(e.latlng);
  trajectoryPolyline.addLatLng(e.latlng);
  console.log(trajectoryWaypoints);
});

//
// add event listener to buttons
//
// clear trajectory
document
  .querySelector("#clearTrajectoryButton")
  .addEventListener("click", () => {
    clearTrajectory();
    popup.close();
    console.log("trajectory cleared");
  });
// clear history
document.querySelector("#clearHistoryButton").addEventListener("click", () => {
  clearHistory();
  console.log("trajectory history cleared");
});
// save history
document
  .querySelector("#downloadHistoryButton")
  .addEventListener("click", downloadHistoryCSV);
// send trajectory
document
  .querySelector("#sendTrajectoryButton")
  .addEventListener("click", () => {
    // trajectory mode
    const mode = Number(document.querySelector("#trajectoryMode").value);

    // trajectory
    const trajectory = {
      mode: mode,
      waypoints: trajectoryWaypoints.map((point) => ({
        lat: point.lat,
        lng: point.lng,
      })),
    };

    // post request
    fetch("/trajectory", {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
      },
      body: JSON.stringify(trajectory),
    })
      .then((res) => {
        if (!res.ok) {
          throw new Error(`HTTP ${res.status}: ${res.statusText}`);
        }

        console.log("Trajectory sent successfully.");
        clearTrajectory();
        popup.close();
      })
      .catch((err) => {
        console.log(`Failed to send trajectory: ${err.message}.`);
      });
  });

// update leaflet map
let lastTelemetryId = -1;
async function fetchTelemetry() {
  try {
    const res = await fetch("/telemetry");
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    const telemetryJSON = await res.json();
    if (!telemetryJSON.ok)
      throw new Error(`Unable to fetch most recent telemetry data`);

    if (telemetryJSON.id !== lastTelemetryId) {
      lastTelemetryId = telemetryJSON.id;
      updateHistory(L.latLng(telemetryJSON.lat, telemetryJSON.lng));
    }
  } catch (err) {
    console.log(`Telemetry request failed: ${err.message}`);
  }
}
setInterval(fetchTelemetry, 500);
