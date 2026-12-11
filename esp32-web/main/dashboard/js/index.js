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

function updateHistory(newPos) {
  historyWaypoints.push(newPos);
  historyPolyline.addLatLng(newPos);

  marker.setLatLng(newPos);
  map.setView(newPos);

  console.log(`now at these coordinates: ${newPos}`);
}

// "click on map" callback
map.on("click", (e) => {
  // notify the user, update trajectories array, update drawn polyline
  popup.setLatLng(e.latlng).setContent(e.latlng.toString()).openOn(map);
  trajectoryWaypoints.push(e.latlng);
  trajectoryPolyline.addLatLng(e.latlng);
  console.log(trajectoryWaypoints);
});

// add event listener to buttons
document
  .querySelector("#clearTrajectoryButton")
  .addEventListener("click", () => {
    clearTrajectory();
    popup.close();
    console.log("trajectory cleared");
  });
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
      updateHistory(L.latlng(telemetryJSON.lat, telemetryJSON.lng));
    }
  } catch (err) {
    console.log(`Telemetry request failed: ${err.message}`);
  }
}
setInterval(fetchTelemetry, 500);
