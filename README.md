# Room Space Lab (v0.1.6)

by Johan Plus Kei

部屋の寸法・6面の材質・家具の配置や散らかり具合・音源とステレオマイクの向きから、初期反射・低域室内モード・後期残響をリアルタイムにシミュレーションする無料空間音響プラグイン（AU / VST3 / Standalone）です。

- 紹介・ブラウザ版ユーティリティ: https://kazufumi01.github.io/room-space/
- 配布ページ（Releases）: https://github.com/kazufumi01/RoomSpaceLab/releases

## 主な機能
- **部屋形状・材質**：直方体 / L字型、6面（床・天井・東西南北壁）の8種材質、5つの生活空間プリセット
- **家具・物体（16種）**：平面図上でドラッグ移動・回転・追加・削除、回転箱形状による経路遮蔽
- **散らかり・粗密分布（Clutter & Density）**：散らかり量・シード・左右/前後/壁際-中央の密度偏りでフラッター抑制と空間ムラを再現
- **3帯域初期反射＋低域モード共振＋16ライン Hadamard FDN**：Eyring 式＋空気吸収による帯域別減衰、15 ms クリックレス切替、手動タイム指定（`Manual decay time`）対応
- **解析・書き出し**：ETC（0–500 ms）・室内モード・T60 減衰カーブ表示、24-bit ステレオ RIR WAV 書き出し、日本語 / English 切替

## 対応環境・ダウンロード
- **macOS 11 以降（Apple Silicon / Intel ユニバーサル）**：Ableton Live で動作確認済み
  - `RoomSpaceLab-0.1.6-mac.pkg`（インストーラー）または `RoomSpaceLab-0.1.6-mac.zip`（手動配置）
- **Windows 10 / 11（64-bit）**：GitHub Actions による自動ビルドのみで **実機未検証**
  - `RoomSpaceLab-0.1.6-win64.exe`（Inno Setup インストーラー）または `RoomSpaceLab-0.1.6-win64.zip`

詳しいインストール手順は [INSTALL.md](INSTALL.md) をご覧ください。

## ライセンス
- 無料配布（個人・教育・商用利用可。無断の再配布・販売は不可 / All rights reserved）
- JUCE（Starter ライセンス）および VST3 SDK を使用しています。VST is a registered trademark of Steinberg Media Technologies GmbH.
