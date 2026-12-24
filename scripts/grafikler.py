import matplotlib.pyplot as plt
import numpy as np

deneyler = [
    "Deney 1\n(Düşük Yük)",
    "Deney 2\n(Yüksek Yük)",
    "Deney 3\n(Kilitlenme)",
    "Deney 4\n(Darboğaz)",
    "Deney 5\n(Döngüsel)",
]

verim = [189.52, 869.52, 138.14, 79.30, 60.03]
ort_bekleme = [0.165, 1.230, 21.970, 57.921, 78.083]
tampon_bloke = [
    667.17 / 1000,
    30735.54 / 1000,
    234797.84 / 1000,
    550581.17 / 1000,
    562114.00 / 1000,
]
kilit_bloke = [
    3078.28 / 1000,
    97607.51 / 1000,
    129556.47 / 1000,
    594.79 / 1000,
    392.89 / 1000,
]

# 1. Verim (Throughput) Grafiği
plt.figure(figsize=(8, 4.5))
bars = plt.bar(deneyler, verim, color="#2b6cb0")
plt.ylabel("Verim (öğe/sn)")
plt.title("Deneylere Göre Sistem Verimi (Throughput)")
plt.grid(axis="y", linestyle="--", alpha=0.5)
for bar in bars:
    plt.text(
        bar.get_x() + bar.get_width() / 2,
        bar.get_height() + 15,
        f"{bar.get_height():.1f}",
        ha="center",
        va="bottom",
        fontsize=9,
    )
plt.tight_layout()
plt.savefig("grafik_verim.png", dpi=300)
plt.show()

# 2. Ortalama Bekleme Süresi Grafiği
plt.figure(figsize=(8, 4.5))
bars = plt.bar(deneyler, ort_bekleme, color="#dd6b20")
plt.ylabel("Ortalama Bekleme (ms / işlem)")
plt.title("Deneylere Göre İşlem Başına Ortalama Bekleme Süresi")
plt.grid(axis="y", linestyle="--", alpha=0.5)
for bar in bars:
    plt.text(
        bar.get_x() + bar.get_width() / 2,
        bar.get_height() + 1.5,
        f"{bar.get_height():.2f}",
        ha="center",
        va="bottom",
        fontsize=9,
    )
plt.tight_layout()
plt.savefig("grafik_bekleme.png", dpi=300)
plt.show()

# 3. Toplam Bloke Süresi Dağılımı (Tampon vs Kilit - Saniye cinsinden)
x = np.arange(len(deneyler))
plt.figure(figsize=(8, 4.5))
plt.bar(x, tampon_bloke, label="Tampon Beklemesi (Semafor)", color="#3182ce")
plt.bar(x, kilit_bloke, bottom=tampon_bloke, label="Kilit Beklemesi (Mutex)", color="#e53e3e")
plt.xticks(x, deneyler)
plt.ylabel("Toplam Bloke Süresi (sn)")
plt.title("Deneylere Göre Toplam Bloke Süresi Dağılımı")
plt.legend()
plt.grid(axis="y", linestyle="--", alpha=0.5)
plt.tight_layout()
plt.savefig("grafik_bloke.png", dpi=300)
plt.show()
