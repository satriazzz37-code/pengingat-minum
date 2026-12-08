// Konfigurasi koneksi Cloud MQTT (WSS agar jalan di GitHub Pages HTTPS tanpa IP lokal)
const BROKER_URL = "wss://broker.emqx.io:8084/mqtt";
const DEFAULT_ROOM_ID = "minum-pintar-01";
const STORAGE_ROOM_KEY = "dashboard_minum_room_id";

let roomId = localStorage.getItem(STORAGE_ROOM_KEY) || DEFAULT_ROOM_ID;
let mqttClient = null;
let lastEspMessageAt = 0;
let lastKnownTotalMl = null;
let hasInitializedForm = false;

// Referensi elemen UI
const el = {
  mqttBadge: document.getElementById("mqttBadge"),
  espBadge: document.getElementById("espBadge"),
  reminderBanner: document.getElementById("reminderBanner"),
  btnStopReminder: document.getElementById("btnStopReminder"),
  hydrationStatus: document.getElementById("hydrationStatus"),
  waterFill: document.getElementById("waterFill"),
  percentText: document.getElementById("percentText"),
  mlText: document.getElementById("mlText"),
  countText: document.getElementById("countText"),
  perDrinkText: document.getElementById("perDrinkText"),
  remainingText: document.getElementById("remainingText"),
  btnAddDrink: document.getElementById("btnAddDrink"),
  btnTestBuzzer: document.getElementById("btnTestBuzzer"),
  btnReset: document.getElementById("btnReset"),
  lastUpdateText: document.getElementById("lastUpdateText"),
  tempValue: document.getElementById("tempValue"),
  tempNote: document.getElementById("tempNote"),
  humValue: document.getElementById("humValue"),
  tiltValue: document.getElementById("tiltValue"),
  tiltState: document.getElementById("tiltState"),
  tiltBar: document.getElementById("tiltBar"),
  settingsForm: document.getElementById("settingsForm"),
  inputTargetMl: document.getElementById("inputTargetMl"),
  inputPerDrink: document.getElementById("inputPerDrink"),
  inputBuzzer: document.getElementById("inputBuzzer"),
  inputRoomId: document.getElementById("inputRoomId"),
  btnApplyRoom: document.getElementById("btnApplyRoom"),
  historyList: document.getElementById("historyList"),
  btnClearLog: document.getElementById("btnClearLog"),
};

el.inputRoomId.value = roomId;

function topicData() {
  return `dashboard_minum/${roomId}/data`;
}

function topicCmd() {
  return `dashboard_minum/${roomId}/cmd`;
}

function todayStorageKey() {
  const d = new Date();
  const y = d.getFullYear();
  const m = String(d.getMonth() + 1).padStart(2, "0");
  const day = String(d.getDate()).padStart(2, "0");
  return `drink_history_${roomId}_${y}-${m}-${day}`;
}

function loadHistory() {
  try {
    return JSON.parse(localStorage.getItem(todayStorageKey()) || "[]");
  } catch {
    return [];
  }
}

function saveHistory(items) {
  localStorage.setItem(todayStorageKey(), JSON.stringify(items.slice(0, 50)));
  renderHistory(items);
}

function addHistoryEntry(addedMl, totalMl, sourceLabel) {
  const items = loadHistory();
  const now = new Date();
  const timeStr = now.toLocaleTimeString("id-ID", {
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit",
  });
  items.unshift({
    time: timeStr,
    addedMl,
    totalMl,
    source: sourceLabel,
  });
  saveHistory(items);
}

function renderHistory(items = loadHistory()) {
  if (!items.length) {
    el.historyList.innerHTML =
      '<li class="history-empty">Belum ada aktivitas minum tercatat hari ini.</li>';
    return;
  }

  el.historyList.innerHTML = items
    .map(
      (item) => `
      <li class="history-item">
        <span><strong>+${item.addedMl} ml</strong> (${item.source})</span>
        <span class="muted">${item.time} &bull; Total ${item.totalMl} ml</span>
      </li>`
    )
    .join("");
}

function setMqttBadge(text, cls) {
  el.mqttBadge.textContent = text;
  el.mqttBadge.className = `badge ${cls}`;
}

function setEspBadge(online) {
  if (online) {
    el.espBadge.textContent = "ESP32: Terhubung";
    el.espBadge.className = "badge badge-ok";
  } else {
    el.espBadge.textContent = "ESP32: Offline / Menunggu";
    el.espBadge.className = "badge badge-off";
  }
}

function connectMqtt() {
  if (mqttClient) {
    mqttClient.end(true);
  }

  setMqttBadge("Menghubungkan Cloud...", "badge-wait");
  const clientId = "web_minum_" + Math.random().toString(16).slice(2, 10);

  mqttClient = mqtt.connect(BROKER_URL, {
    clientId,
    clean: true,
    reconnectPeriod: 3000,
    connectTimeout: 10000,
  });

  mqttClient.on("connect", () => {
    setMqttBadge("Cloud Terhubung", "badge-ok");
    mqttClient.subscribe(topicData(), { qos: 0 });
  });

  mqttClient.on("reconnect", () => {
    setMqttBadge("Menghubungkan Ulang...", "badge-wait");
  });

  mqttClient.on("offline", () => {
    setMqttBadge("Cloud Terputus", "badge-off");
  });

  mqttClient.on("error", () => {
    setMqttBadge("Gagal Koneksi Cloud", "badge-off");
  });

  mqttClient.on("message", (topic, payload) => {
    if (topic !== topicData()) return;
    try {
      const data = JSON.parse(payload.toString());
      handleSensorPayload(data);
    } catch (err) {
      console.error("Format JSON dari ESP32 tidak valid:", err);
    }
  });
}

function sendCommand(payloadObj) {
  if (!mqttClient || !mqttClient.connected) {
    alert("Koneksi Cloud MQTT belum terhubung. Tunggu sebentar lalu coba lagi.");
    return;
  }
  mqttClient.publish(topicCmd(), JSON.stringify(payloadObj));
}

function handleSensorPayload(data) {
  lastEspMessageAt = Date.now();
  setEspBadge(true);

  const suhu = Number(data.suhu);
  const kelembapan = Number(data.kelembapan);
  const sudut = Number(data.sudut || 0);
  const sedangMiring = Boolean(data.sedangMiring);
  const jumlahMinum = Number(data.jumlahMinum || 0);
  const totalMl = Number(data.totalMl || 0);
  const targetMl = Math.max(1, Number(data.targetMl || 2000));
  const mlPerMinum = Number(data.mlPerMinum || 200);
  const buzzerAktif = data.buzzerAktif !== undefined ? Boolean(data.buzzerAktif) : true;
  const pengingatAktif = Boolean(data.pengingatAktif);

  // Catat riwayat jika totalMl bertambah dibanding nilai terakhir yang diketahui
  if (lastKnownTotalMl !== null && totalMl > lastKnownTotalMl) {
    const selisih = totalMl - lastKnownTotalMl;
    const sumber = sedangMiring ? "Sensor MPU6050" : "Tercatat";
    addHistoryEntry(selisih, totalMl, sumber);
  }
  lastKnownTotalMl = totalMl;

  // Update progress minum
  const pct = Math.min(100, Math.round((totalMl / targetMl) * 100));
  const sisa = Math.max(0, targetMl - totalMl);

  el.waterFill.style.height = `${pct}%`;
  el.percentText.textContent = `${pct}%`;
  el.mlText.textContent = `${totalMl} / ${targetMl} ml`;
  el.countText.textContent = `${jumlahMinum} kali`;
  el.perDrinkText.textContent = `${mlPerMinum} ml`;
  el.remainingText.textContent = sisa === 0 ? "Target Tercapai!" : `${sisa} ml`;

  if (pct >= 100) {
    el.hydrationStatus.textContent = "Target Terpenuhi";
  } else if (pct >= 50) {
    el.hydrationStatus.textContent = "Progres Bagus";
  } else {
    el.hydrationStatus.textContent = "Perlu Minum Lagi";
  }

  // Banner pengingat
  el.reminderBanner.classList.toggle("hidden", !pengingatAktif);

  // Update sensor DHT22
  if (!Number.isNaN(suhu) && suhu > -40) {
    el.tempValue.textContent = `${suhu.toFixed(1)} °C`;
    el.tempNote.textContent =
      suhu >= 30
        ? "Cuaca panas: disarankan minum lebih sering"
        : "Suhu lingkungan normal";
  } else {
    el.tempValue.textContent = "-- °C";
    el.tempNote.textContent = "Sensor DHT22 belum terbaca";
  }

  if (!Number.isNaN(kelembapan) && kelembapan >= 0) {
    el.humValue.textContent = `${kelembapan.toFixed(1)} %`;
  } else {
    el.humValue.textContent = "-- %";
  }

  // Update sensor MPU6050
  el.tiltValue.textContent = `${sudut.toFixed(1)} °`;
  const barPct = Math.min(100, Math.round((sudut / 90) * 100));
  el.tiltBar.style.width = `${barPct}%`;

  if (sedangMiring) {
    el.tiltState.textContent = "Sedang Minum!";
    el.tiltState.className = "badge badge-active";
  } else {
    el.tiltState.textContent = "Botol Tegak";
    el.tiltState.className = "badge badge-off";
  }

  el.lastUpdateText.textContent =
    "Update: " +
    new Date().toLocaleTimeString("id-ID", {
      hour: "2-digit",
      minute: "2-digit",
      second: "2-digit",
    });

  // Sinkronkan form pengaturan hanya di awal agar input user tidak tertimpa saat mengetik
  if (!hasInitializedForm) {
    el.inputTargetMl.value = targetMl;
    el.inputPerDrink.value = mlPerMinum;
    el.inputBuzzer.checked = buzzerAktif;
    hasInitializedForm = true;
  }
}

// Cek status online ESP32 setiap 3 detik
setInterval(() => {
  if (lastEspMessageAt === 0) return;
  const elapsed = Date.now() - lastEspMessageAt;
  setEspBadge(elapsed <= 15000);
}, 3000);

// Event tombol aksi
el.btnAddDrink.addEventListener("click", () => {
  sendCommand({ aksi: "tambah" });
});

el.btnTestBuzzer.addEventListener("click", () => {
  sendCommand({ aksi: "tes_buzzer" });
});

el.btnReset.addEventListener("click", () => {
  if (confirm("Reset hitungan minum hari ini ke 0?")) {
    sendCommand({ aksi: "reset" });
    lastKnownTotalMl = 0;
  }
});

el.btnStopReminder.addEventListener("click", () => {
  sendCommand({ aksi: "tambah" });
});

el.settingsForm.addEventListener("submit", (e) => {
  e.preventDefault();
  const targetMl = Math.max(500, Number(el.inputTargetMl.value) || 2000);
  const mlPerMinum = Math.max(50, Number(el.inputPerDrink.value) || 200);
  const buzzerAktif = el.inputBuzzer.checked;

  sendCommand({
    aksi: "config",
    targetMl,
    mlPerMinum,
    buzzerAktif,
  });
});

el.btnApplyRoom.addEventListener("click", () => {
  const newRoom = el.inputRoomId.value.trim().replace(/[^a-zA-Z0-9_-]/g, "");
  if (!newRoom) {
    alert("ID Kanal tidak boleh kosong.");
    return;
  }
  roomId = newRoom;
  el.inputRoomId.value = roomId;
  localStorage.setItem(STORAGE_ROOM_KEY, roomId);
  lastEspMessageAt = 0;
  lastKnownTotalMl = null;
  hasInitializedForm = false;
  setEspBadge(false);
  renderHistory();
  connectMqtt();
});

el.btnClearLog.addEventListener("click", () => {
  saveHistory([]);
});

// Mulai otomatis saat halaman dibuka
renderHistory();
connectMqtt();
