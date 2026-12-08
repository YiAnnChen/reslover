# easyresolver

## STM32F446RETx Resolver 量測

| MCU 腳位 | 接法 |
| --- | --- |
| PA4（DAC_OUT1） | 接至 TSB582 激勵前級輸入，經驅動器送入 Resolver 初級線圈 |
| PA0（ADC1_IN0） | 接收 TSB514 調理後的 SIN 電壓 |
| PA1（ADC2_IN1） | 接收 TSB514 調理後的 COS 電壓 |

MCU 與類比前端需共地。PA0、PA1 的電壓須介於 VSSA 與 ADC 參考電壓之間。
在 3.3 V 參考下，類比前端可將訊號偏壓設在約 1.65 V，並保留兩側的擺幅空間。

### 取樣與角度

TIM2 每 2 µs 用 DMA 更新 PA4，50 個取樣點形成 10 kHz 正弦波。
DAC 以中點碼 2048 為中心，沿用原專案的 1600 碼峰值，3.3 V 參考下約為 2.58 Vpp。
TIM3 以 TIM2 的更新事件為時鐘，每 25 個事件同時觸發 ADC1 與 ADC2。
ADC DMA 將兩路資料打包，連續收集激勵正、負半週各一組數值，每 100 µs 取得一對。
取樣點依照激勵相位安排，因此繞組訊號在該時間點的電壓也可能低於其偏壓。

每路以（正半週電壓 − 負半週電壓）÷ 2 去除直流偏壓，再套用通道增益。
`rotor = atan2(SIN, COS)` 輸出 −180° 到 +180° 的有號角，
`absolute = wrap360(rotor − 機械零位)` 輸出 0°（含）到 360°（不含）的單圈角。
單圈角假設使用 1× Resolver，也就是轉軸一圈對應一個 SIN/COS 週期。
多速 Resolver 的訊號每圈重複，若要辨識整圈的機械絕對角，需要額外的扇區資訊。

### 燒錄、監看與校正

```sh
make
make flash
make monitor
```

RTT 每 250 ms 顯示 PA0、PA1 在激勵正／負半週的電壓，以及 `rotor` 和
`absolute`。訊號太小、ADC 讀到飽和碼或取樣鏈發生錯誤時，會顯示狀態。

- 在已知的 0° 和 90° 位置檢查 COS 和 SIN。若前端帶來相位延遲，可調整
  `Core/Src/main.c` 的 `FIRST_ADC_TRIGGER_UPDATE`，每步 2 µs。
  在固定角度選擇讓正、負半週電壓差最大的取樣點。
- 在 `App/Resolver/resolver.c` 設定 `SIN_SCALE`、`COS_SCALE` 以校正增益或極性，
  並將機械零位時的 `rotor` 角填入 `MECHANICAL_ZERO_DEG`。
  `ADC_REFERENCE_MV` 可填入實測的 ADC 參考電壓。

參考資料包含 ST 展示的同步取樣與三角函數解法，以及 STM32F446 的 ADC 雙同步模式。
[ST Resolver 簡報，第 19–21 頁](https://www.st.com/content/dam/specialevents-assets/dc22/pdf/room-2-7-stdevcon22-session-rotational-measurements-w-resolvers.pdf#page=19)、
[STM32F446 參考手冊 RM0390，第 13.9.2 節](https://www.st.com/resource/en/reference_manual/dm00135183.pdf#page=370)。
