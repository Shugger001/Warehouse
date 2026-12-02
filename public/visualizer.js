(() => {
  "use strict";

  const mapRows = [
    "############",
    "#S...#.....#",
    "#.#..#.#.#G#",
    "#.#...##...#",
    "#...##...#.#",
    "###....#...#",
    "#..........#",
    "############"
  ];
  const directions = [
    { name: "north", short: "N", row: -1, col: 0 },
    { name: "east", short: "E", row: 0, col: 1 },
    { name: "south", short: "S", row: 1, col: 0 },
    { name: "west", short: "W", row: 0, col: -1 }
  ];
  const speedNames = ["Slow", "Easy", "Normal", "Quick", "Fast"];
  const speedDelays = [1000, 700, 470, 290, 160];

  const ui = {
    columns: document.querySelector("#column-labels"),
    rows: document.querySelector("#row-labels"),
    grid: document.querySelector("#warehouse-grid"),
    frames: document.querySelector("#stack-frames"),
    stackCount: document.querySelector("#stack-count"),
    explored: document.querySelector("#metric-explored"),
    backtracks: document.querySelector("#metric-backtracks"),
    peak: document.querySelector("#metric-depth"),
    statusText: document.querySelector("#status-text"),
    statusDot: document.querySelector("#status-dot"),
    runButton: document.querySelector("#run-button"),
    runLabel: document.querySelector("#run-label"),
    stepButton: document.querySelector("#step-button"),
    resetButton: document.querySelector("#reset-button"),
    speed: document.querySelector("#speed-range"),
    speedName: document.querySelector("#speed-name"),
    moveKind: document.querySelector("#move-kind"),
    moveHeadline: document.querySelector("#move-headline"),
    moveDetail: document.querySelector("#move-detail"),
    moveCount: document.querySelector("#move-count"),
    moveMarker: document.querySelector(".move-marker")
  };

  const start = locate("S");
  const goal = locate("G");
  let bot;
  let running = false;
  let runTimer = null;
  let moveCount = 0;

  function locate(marker) {
    for (let row = 0; row < mapRows.length; row += 1) {
      const col = mapRows[row].indexOf(marker);
      if (col !== -1) return { row, col };
    }
    throw new Error(`Map is missing ${marker}.`);
  }

  function key(position) {
    return `${position.row},${position.col}`;
  }

  function coordinate(position) {
    return `(${String(position.row + 1).padStart(2, "0")}, ${String(position.col + 1).padStart(2, "0")})`;
  }

  function samePosition(a, b) {
    return a.row === b.row && a.col === b.col;
  }

  function inBounds(position) {
    return position.row >= 0 && position.row < mapRows.length &&
      position.col >= 0 && position.col < mapRows[0].length;
  }

  function isOpen(position) {
    return inBounds(position) && mapRows[position.row][position.col] !== "#";
  }

  function makeBot() {
    return {
      frames: [{ location: { ...start }, nextDirection: 0 }],
      visited: new Set([key(start)]),
      status: "exploring",
      decisions: 0,
      explored: 1,
      backtracks: 0,
      peakDepth: 1
    };
  }

  function makePosition(row, col) {
    return { row, col };
  }

  function nextStep() {
    if (bot.status !== "exploring") return null;
    bot.decisions += 1;

    const current = bot.frames[bot.frames.length - 1];
    if (samePosition(current.location, goal)) {
      bot.status = "found";
      return {
        kind: "found",
        headline: "Destination reached.",
        detail: `The goal frame is on top at ${coordinate(goal)}.`
      };
    }

    if (current.nextDirection === directions.length) {
      const deadEnd = current.location;
      bot.frames.pop();
      if (bot.frames.length === 0) {
        bot.status = "no-route";
        return {
          kind: "pop",
          headline: "No route to the destination.",
          detail: "The start frame was popped after every reachable aisle was explored."
        };
      }
      bot.backtracks += 1;
      return {
        kind: "pop",
        headline: `Dead end at ${coordinate(deadEnd)}.`,
        detail: `Pop that frame and return to ${coordinate(bot.frames[bot.frames.length - 1].location)}.`
      };
    }

    const directionIndex = current.nextDirection;
    current.nextDirection += 1;
    const direction = directions[directionIndex];
    const next = makePosition(
      current.location.row + direction.row,
      current.location.col + direction.col
    );

    if (!inBounds(next)) {
      return {
        kind: "blocked",
        headline: `${direction.name} reaches the map boundary.`,
        detail: `The frame at ${coordinate(current.location)} stays on top.`
      };
    }
    if (!isOpen(next)) {
      return {
        kind: "blocked",
        headline: `${direction.name} is blocked by a shelf.`,
        detail: `The robot stays at ${coordinate(current.location)} and checks the next direction.`
      };
    }
    if (bot.visited.has(key(next))) {
      return {
        kind: "checked",
        headline: `${coordinate(next)} was already explored.`,
        detail: "The visited map prevents the robot from looping back into this aisle."
      };
    }

    bot.visited.add(key(next));
    bot.explored += 1;
    bot.frames.push({ location: next, nextDirection: 0 });
    bot.peakDepth = Math.max(bot.peakDepth, bot.frames.length);

    if (samePosition(next, goal)) {
      bot.status = "found";
      return {
        kind: "push",
        headline: `Destination reached at ${coordinate(next)}.`,
        detail: `Push the goal frame onto the stack. The route has ${bot.frames.length} locations.`
      };
    }
    return {
      kind: "push",
      headline: `Explore ${direction.name} to ${coordinate(next)}.`,
      detail: "Push the new location onto the top of the stack."
    };
  }

  function renderMap() {
    ui.columns.replaceChildren();
    ui.rows.replaceChildren();
    ui.grid.replaceChildren();

    for (let col = 0; col < mapRows[0].length; col += 1) {
      const label = document.createElement("span");
      label.textContent = String(col + 1).padStart(2, "0");
      ui.columns.append(label);
    }
    for (let row = 0; row < mapRows.length; row += 1) {
      const label = document.createElement("span");
      label.textContent = String(row + 1).padStart(2, "0");
      ui.rows.append(label);
    }

    const route = new Set(bot.frames.map(frame => key(frame.location)));
    const current = bot.frames.length ? bot.frames[bot.frames.length - 1].location : null;
    const robotTemplate = document.querySelector("#robot-icon-template");

    mapRows.forEach((line, row) => {
      [...line].forEach((tile, col) => {
        const position = { row, col };
        const cellKey = key(position);
        const cell = document.createElement("div");
        const classes = ["cell", tile === "#" ? "cell--wall" : "cell--open"];
        if (bot.visited.has(cellKey) && tile !== "#") classes.push("cell--visited");
        if (route.has(cellKey) && tile !== "#") classes.push("cell--route");
        if (samePosition(position, start)) classes.push("cell--start");
        if (samePosition(position, goal)) classes.push("cell--goal");
        if (current && samePosition(position, current)) classes.push("cell--robot");
        cell.className = classes.join(" ");
        cell.setAttribute("role", "gridcell");

        let description = tile === "#" ? "Shelf or wall" : "Open aisle";
        if (samePosition(position, start)) description = "Robot start";
        if (samePosition(position, goal)) description = "Destination";
        if (bot.visited.has(cellKey) && !samePosition(position, start) && !samePosition(position, goal)) {
          description = "Explored aisle";
        }
        if (current && samePosition(position, current)) description = "Robot current location";
        cell.setAttribute("aria-label", `${description}, row ${row + 1}, column ${col + 1}`);

        if (current && samePosition(position, current)) {
          cell.append(robotTemplate.content.cloneNode(true));
        } else if (samePosition(position, goal)) {
          const goalMark = document.createElement("span");
          goalMark.className = "goal-mark";
          goalMark.setAttribute("aria-hidden", "true");
          goalMark.textContent = "◎";
          cell.append(goalMark);
        }
        ui.grid.append(cell);
      });
    });
  }

  function renderStack() {
    ui.frames.replaceChildren();
    const ordered = [...bot.frames].reverse();
    ui.stackCount.textContent = String(bot.frames.length).padStart(2, "0");

    if (ordered.length === 0) {
      const empty = document.createElement("div");
      empty.className = "stack-empty";
      empty.textContent = "The stack is empty. No open route remains.";
      ui.frames.append(empty);
      return;
    }

    ordered.forEach((frame, index) => {
      const item = document.createElement("div");
      item.className = `stack-frame${index === 0 ? " is-top" : ""}`;
      const depth = bot.frames.length - index;
      const nextDirection = directions[frame.nextDirection];
      const location = document.createElement("div");
      location.className = "frame-location";
      const coordinateLabel = document.createElement("strong");
      coordinateLabel.textContent = coordinate(frame.location);
      const locationType = document.createElement("small");
      locationType.textContent = samePosition(frame.location, start) ? "Start location" :
        (samePosition(frame.location, goal) ? "Destination" : "Aisle frame");
      location.append(coordinateLabel, locationType);

      const depthLabel = document.createElement("span");
      depthLabel.className = "frame-depth";
      depthLabel.textContent = String(depth).padStart(2, "0");

      const nextLabel = document.createElement("div");
      nextLabel.className = "frame-next";
      const nextCaption = document.createElement("span");
      nextCaption.textContent = "next check";
      const nextValue = document.createElement("strong");
      nextValue.textContent = nextDirection ? `${nextDirection.short} · ${nextDirection.name}` : "POP · backtrack";
      nextLabel.append(nextCaption, nextValue);
      item.append(depthLabel, location, nextLabel);
      ui.frames.append(item);
    });
  }

  function renderStatus() {
    const labels = {
      exploring: running ? "Exploring" : (bot.decisions === 0 ? "Ready to explore" : "Paused · exploring"),
      found: "Destination found",
      "no-route": "No route found"
    };
    ui.statusText.textContent = labels[bot.status];
    ui.statusDot.classList.toggle("is-running", running);
    ui.statusDot.classList.toggle("is-found", bot.status === "found");
    ui.explored.textContent = String(bot.explored).padStart(2, "0");
    ui.backtracks.textContent = String(bot.backtracks).padStart(2, "0");
    ui.peak.textContent = String(bot.peakDepth).padStart(2, "0");
    ui.runButton.classList.toggle("is-running", running);
    ui.runLabel.textContent = running ? "Pause exploration" :
      (bot.status === "exploring" && bot.decisions > 0 ? "Continue exploring" : "Run exploration");
    ui.stepButton.disabled = running || bot.status !== "exploring";
    ui.runButton.disabled = bot.status !== "exploring" && !running;
  }

  function renderMove(result) {
    if (!result) return;
    moveCount += 1;
    ui.moveKind.textContent = result.kind === "push" ? "Push · explore" :
      result.kind === "pop" ? "Pop · backtrack" :
        result.kind === "found" ? "Goal reached" :
          result.kind === "blocked" ? "Direction blocked" : "Visited · skip";
    ui.moveHeadline.textContent = result.headline;
    ui.moveDetail.textContent = result.detail;
    ui.moveCount.textContent = `MOVE ${String(moveCount).padStart(2, "0")}`;
    ui.moveMarker.className = `move-marker kind-${result.kind}`;
  }

  function render() {
    renderMap();
    renderStack();
    renderStatus();
  }

  function doStep() {
    const result = nextStep();
    renderMove(result);
    render();
    if (bot.status !== "exploring") stopRun();
  }

  function runTick() {
    if (!running || bot.status !== "exploring") return;
    doStep();
    if (running && bot.status === "exploring") {
      runTimer = window.setTimeout(runTick, speedDelays[Number(ui.speed.value) - 1]);
    }
  }

  function startRun() {
    if (bot.status !== "exploring") return;
    running = true;
    renderStatus();
    runTimer = window.setTimeout(runTick, speedDelays[Number(ui.speed.value) - 1]);
  }

  function stopRun() {
    running = false;
    if (runTimer !== null) window.clearTimeout(runTimer);
    runTimer = null;
    renderStatus();
  }

  function reset() {
    running = false;
    if (runTimer !== null) window.clearTimeout(runTimer);
    runTimer = null;
    bot = makeBot();
    moveCount = 0;
    ui.moveKind.textContent = "Ready";
    ui.moveHeadline.textContent = "The robot is waiting at the start.";
    ui.moveDetail.textContent = "Step through the map to see a new frame join the stack.";
    ui.moveCount.textContent = "MOVE 00";
    ui.moveMarker.className = "move-marker";
    render();
  }

  ui.runButton.addEventListener("click", () => {
    if (running) stopRun();
    else startRun();
  });
  ui.stepButton.addEventListener("click", doStep);
  ui.resetButton.addEventListener("click", reset);
  ui.speed.addEventListener("input", () => {
    ui.speedName.textContent = speedNames[Number(ui.speed.value) - 1];
  });
  document.addEventListener("keydown", event => {
    if (event.code !== "Space" || event.target.matches("button, input, a")) return;
    event.preventDefault();
    if (running) stopRun();
    else if (bot.status === "exploring") doStep();
  });

  reset();
})();
