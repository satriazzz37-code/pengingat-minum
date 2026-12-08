# Panduan Perbaikan Dokumen Word (Proyek PiL)

Berikut adalah koreksi siap pakai untuk memperbaiki kesalahan pada dokumen Word **DOKUMEN PENJELASAN PROYEK PiL** sesuai hasil pemeriksaan.

---

## 1. Tambahan Acuan Awal (Bagian 5 & Daftar Pustaka)
Tambahkan makalah acuan Fuzzy awal yang sebelumnya belum ada di dokumen:
- **Wijanarko, Abdurohman, & Putrada**, *"A Fuzzy Logic Based IoT for Smart Water Bottle"* (IEEE Xplore ID: `9161100` — pastikan mencantumkan tahun terbit dan nama prosiding resmi dari halaman IEEE Xplore).
- **Peran di dokumen**: Menjadi acuan awal arsitektur *smart water bottle* (input level air & suhu, keluaran 3 kelas *Low/Medium/High*, serta pengujian notifikasi dengan periode 3 jam selama sehari).

---

## 2. Perbaikan Bagian 6.1 (Pembeda) & Jawaban T8
**Yang harus dihapus dari klaim pembeda:**
- Keluaran 3 kelas (*Sedikit/Secukupnya/Banyak*) dan periode pengingat 3 jam **bukan pembeda**, karena diwarisi dari acuan Wijanarko dkk. (IEEE Xplore 9161100).

**Teks pengganti untuk Bagian 6.1 & Jawaban T8:**
> Pembeda penelitian ini dari acuan awal (*Smart Water Bottle IoT + Fuzzy* oleh Wijanarko dkk.) dan anjuran umum adalah:
> 1. **Penambahan input profil pengguna** (usia, jenis kelamin, berat badan), **aktivitas fisik** (langkah dari MPU6050), dan **kelembapan** (DHT22), selain suhu.
> 2. **Penggantian metode ke Random Forest** dengan nilai acuan ilmiah dari **persamaan water turnover Yamada dkk. (2022)**, bukan sekadar aturan fuzzy manual.
> 3. **Penyimpanan riwayat dan basis data terstruktur** (SQLite / ekspor CSV ke GitHub) yang belum ada pada rancangan awal.

---

## 3. Perbaikan Bagian 10.1 (Perbandingan Rangkaian)
Hapus kalimat asumsi *"Belum tentu dipakai / Tambahan bila belum ada"* pada DHT22 dan MPU6050. Ganti tabel/keterangan menjadi:
- Rangkaian sensor inti **tidak berubah** dari rancangan awal di `.ino`:
  - **MPU6050** sudah ada pada `SDA = GPIO 21`, `SCL = GPIO 22`.
  - **DHT22** sudah ada pada `GPIO 4`.
  - **LED** sudah ada pada `GPIO 2`.
  - **Buzzer** pada `GPIO 18` (jika digunakan sebagai pengingat suara).
  - **Penambahan baru (opsional)**: hanya **tombol uji pada GPIO 15**.

---

## 4. Perbaikan Daftar Pustaka & Kutipan
1. **Lengkapi Penulis Referensi [7] (BMC Research Notes 2011;4:512)**:
   > **Ohkawara, K., Ishikawa-Takata, K., Park, J. H., Tabata, I., & Tanaka, S.** (2011). How much locomotive activity is needed for an active physical activity level: Analysis of total step counts. *BMC Research Notes*, 4, 512. https://doi.org/10.1186/1756-0500-4-512
   - Titik konversi PAL dari makalah ini sudah terverifikasi:
     - Hari rendah: `8.973` langkah → PAL `1,42`
     - Hari *vigorous*: `23.755` langkah → PAL `1,74`
     - Hari moderat: `29.588` langkah → PAL `1,82` *(label tidak tertukar; hari moderat memang memiliki langkah lebih banyak)*.
2. **Referensi [10] Hastie, Tibshirani, & Friedman (2009)**:
   - Saat ini belum dikutip di badan teks. Tambahkan kutipan `(Hastie dkk., 2009)` di **Bagian 7.2** (penjelasan metode *tree-based / ensemble learning*), atau hapus dari Daftar Pustaka jika tidak dirujuk.
3. **Verifikasi Poin Lain di Dokumen Asli**:
   - **Jumlah negara pada Yamada dkk. (2022)**: cek versi terbit resmi jurnal *Science* (2022) — ringkasan berbeda menyebut 23 atau 26 negara; pastikan angka di Bagian 2 sesuai naskah terbit.
   - **Dolci dkk. (2022)**: periksa teks asli artikel *Scientific Reports* (2022) untuk memastikan detail metode (Random Forest/XGBoost), saran lanjutan (suhu & aktivitas), serta kutipan EFSA 20%.
4. **Daftar Isi di Microsoft Word**:
   - Klik kanan pada area Daftar Isi → pilih **Update Field** → **Update entire table** agar nomor halaman dan judul bab muncul.

---

## 5. Persiapan Jawaban untuk Dua Risiko Pertanyaan Penguji

### Risiko 1: Konversi Langkah ke PAL Terlalu Rendah
- **Isu**: Pada studi DLW dengan 41 dewasa di makalah yang sama, PAL rata-rata `1,73` terjadi pada sekitar `10.022` langkah (dan tidak signifikan secara statistik), sedangkan kalorimeter memberi PAL `1,42` pada `8.973` langkah. Selisih sekitar `0,3` PAL setara kira-kira `220 ml/hari` lebih rendah (`0,3 × 1076 × 0,68 ≈ 220 ml`).
- **Jawaban yang disarankan**:
  > *"Benar, konversi langkah ke PAL adalah titik terlemah sistem ini karena berasal dari studi kalorimeter 11 orang dan berpotensi meremehkan sekitar 0,3 PAL (~220 ml/hari). Karena itu, parameter konversi dipisahkan sebagai konstanta terukur dan keterbatasan ini ditulis eksplisit agar nantinya bisa diganti dengan sensor/kalibrasi aktivitas yang lebih akurat."*

### Risiko 2: Dominansi Suhu & Perbedaan Suhu Luar vs Dalam Ruangan
- **Isu**: Suhu menjadi fitur paling dominan (kepentingan fitur ~`0,41`). Di sekitar `29 °C`, setiap kenaikan `1 °C` pada DHT22 menaikkan estimasi sekitar `60 ml/hari`, padahal persamaan Yamada memakai suhu **udara luar** sedangkan DHT22 mengukur suhu **dalam ruangan**.
- **Jawaban yang disarankan**:
  > *"Betul, persamaan Yamada menggunakan data iklim luar ruang, sedangkan DHT22 membaca suhu ruangan. Pengaruhnya paling terasa di ruangan panas atau tidak ber-AC; sedangkan pada ruangan ber-AC, estimasi cenderung lebih rendah. Ke depannya sistem dapat membaca data suhu cuaca luar (API cuaca) sebagai pembanding suhu ruangan."*
