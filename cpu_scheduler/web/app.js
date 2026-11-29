const $ = (selector) => document.querySelector(selector);
const rowsEl = $("#process-rows");
const resultRows = $("#result-rows");
const runButton = $("#run-button");
let toastTimer;

function showToast(message, isError = false) {
  const toast = $("#toast");
  toast.textContent = message;
  toast.classList.toggle("error", isError);
  toast.classList.add("show");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("show"), 3200);
}

function addProcess(arrival = 0, burst = 1, priority = 1) {
  const index = rowsEl.children.length + 1;
  const row = document.createElement("tr");
  row.innerHTML = `
    <td class="process-id">P${index}</td>
    <td><input type="number" min="0" step="1" value="${arrival}" aria-label="P${index} arrival time"></td>
    <td><input type="number" min="1" step="1" value="${burst}" aria-label="P${index} burst time"></td>
    <td><input type="number" step="1" value="${priority}" aria-label="P${index} priority"></td>
    <td><button class="remove-row" type="button" aria-label="Remove P${index}" title="Remove process">×</button></td>`;
  row.querySelector(".remove-row").addEventListener("click", () => {
    if (rowsEl.children.length === 1) return showToast("At least one process is required.", true);
    row.remove();
    renumberRows();
  });
  rowsEl.appendChild(row);
  updateCount();
}

function renumberRows() {
  [...rowsEl.children].forEach((row, i) => {
    row.querySelector(".process-id").textContent = `P${i + 1}`;
    row.querySelectorAll("input").forEach((input, j) => {
      input.setAttribute("aria-label", `P${i + 1} ${["arrival time","burst time","priority"][j]}`);
    });
    row.querySelector(".remove-row").setAttribute("aria-label", `Remove P${i + 1}`);
  });
  updateCount();
}

function updateCount() {
  const count = rowsEl.children.length;
  $("#process-count").textContent = `${String(count).padStart(2,"0")} PROCESSES`;
}

function readProcesses() {
  return [...rowsEl.children].map((row, index) => {
    const values = [...row.querySelectorAll("input")].map(input => {
      const value = input.value.trim();
      if (value === "" || !Number.isInteger(Number(value))) throw new Error(`P${index + 1}: enter valid whole numbers.`);
      return Number(value);
    });
    const [arrival, burst, priority] = values;
    if (arrival < 0) throw new Error(`P${index + 1}: arrival time must be 0 or greater.`);
    if (burst <= 0) throw new Error(`P${index + 1}: burst time must be greater than 0.`);
    return { arrival, burst, priority };
  });
}

function renderGantt(segments) {
  const track = $("#gantt-track");
  const times = $("#gantt-times");
  track.replaceChildren();
  times.replaceChildren();
  const total = Math.max(1, segments.reduce((sum, s) => sum + (s.end - s.start), 0));
  segments.forEach(segment => {
    const duration = segment.end - segment.start;
    const block = document.createElement("div");
    block.className = `gantt-segment${segment.processId === -1 ? " idle" : ""}`;
    block.style.width = `${Math.max(68, duration / total * 650)}px`;
    block.textContent = segment.label;
    block.title = `${segment.label}: ${segment.start} → ${segment.end}`;
    track.appendChild(block);
    const tick = document.createElement("div");
    tick.className = "gantt-time";
    tick.style.width = `${Math.max(68, duration / total * 650)}px`;
    tick.textContent = segment.start;
    times.appendChild(tick);
  });
  const end = document.createElement("div");
  end.className = "gantt-time";
  end.textContent = segments.length ? segments[segments.length - 1].end : "0";
  times.appendChild(end);
  $("#gantt-empty").classList.add("hidden");
  $("#gantt-content").classList.remove("hidden");
}

function renderResults(data) {
  resultRows.replaceChildren();
  data.processes.forEach(process => {
    const row = document.createElement("tr");
    [ `P${process.id}`, process.arrival, process.burst, process.priority,
      process.completion, process.turnaround, process.waiting
    ].forEach(value => {
      const cell = document.createElement("td");
      cell.textContent = value;
      row.appendChild(cell);
    });
    resultRows.appendChild(row);
  });
  $("#average-waiting-time").textContent = Number(data.averageWaitingTime).toFixed(2);
}

async function runScheduler() {
  let processes;
  try {
    processes = readProcesses();
    if (!processes.length) throw new Error("Add at least one process before running the scheduler.");
  } catch (error) {
    return showToast(error.message, true);
  }
  const algorithm = $("#algorithm").value;
  runButton.disabled = true;
  runButton.innerHTML = '<span class="play-icon">◌</span> Calculating…';
  try {
    const response = await fetch("/api/schedule", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ algorithm, processes })
    });
    const data = await response.json();
    if (!response.ok) throw new Error(data.error || "The scheduler could not complete this request.");
    renderGantt(data.gantt);
    renderResults(data);
    showToast("Scheduling completed successfully.");
    $("#results").scrollIntoView({ behavior: "smooth", block: "nearest" });
  } catch (error) {
    showToast(error.message || "Unable to connect to the scheduler API.", true);
  } finally {
    runButton.disabled = false;
    runButton.innerHTML = '<span class="play-icon">▶</span> Run scheduler';
  }
}

function resetWorkspace() {
  rowsEl.replaceChildren();
  addProcess(0, 1, 1); addProcess(0, 1, 1); addProcess(0, 1, 1);
  $("#algorithm").value = "priority_preemptive";
  $("#average-waiting-time").textContent = "—";
  $("#gantt-content").classList.add("hidden");
  $("#gantt-empty").classList.remove("hidden");
  resultRows.innerHTML = '<tr class="placeholder-row"><td colspan="7">Your calculated process metrics will appear here.</td></tr>';
}

$("#add-process").addEventListener("click", () => addProcess());
$("#run-button").addEventListener("click", runScheduler);
$("#clear-button").addEventListener("click", resetWorkspace);
document.addEventListener("keydown", event => {
  if ((event.ctrlKey || event.metaKey) && event.key === "Enter") runScheduler();
});
addProcess(0, 5, 2); addProcess(1, 3, 1); addProcess(2, 4, 3);
