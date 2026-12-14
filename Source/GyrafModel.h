#pragma once

// =============================================================================
//  From GCO BusComp DM (https://github.com/juangasco/GCO-BusComp-DM2), used here as the
//  "GCO Bus" compressor type. Only change: setNoiseEnabled() (noise/hum off by default).
//  Modelo del compresor (sin dependencias de JUCE)
//  Ajustado con mediciones de un compresor tipo SSL "Type 4000" DIY (VCA 2180B)
//  grabado a traves de una interfaz Audient, con tonos de prueba a 48 kHz.
//
//  Cadena por muestra:
//    detector RMS rapido (stereo linkeado)
//      -> curva estatica (threshold / ratio / knee, segun la posicion de cada perilla)
//      -> suavizado asimetrico de la reduccion de ganancia (attack / release, en dB)
//      -> via de rizado filtrada (aporta los armonicos de graves que mide el original)
//      -> ganancia + makeup
// =============================================================================

#include <algorithm>
#include <cmath>

namespace Gyraf
{
    constexpr int kNumThreshold = 11;   // posiciones 0..10 (0 = el que menos comprime)
    constexpr int kNumRatio     = 3;    // 2:1, 4:1, 10:1
    constexpr int kNumAttack    = 6;    // F, 2, 3, 4, 5, S
    constexpr int kNumRelease   = 5;    // F, 2, 3, S, A (auto)
    constexpr int kDetOS        = 4;    // sobremuestreo del detector
    constexpr int kNumMakeup    = 11;   // posiciones 1..11

    // ---- Curvas medidas por posicion de threshold y ratio ---------------------
    // T = donde empieza a comprimir (dB RMS), R = ratio real, K = ancho del knee (dB)
    // Medido: puntos 0, 2, 4, 6 y 8 en los tres ratios (0 y 2 con ataque/release F del modelo).
    // El resto (1, 3, 5, 7, 9, 10) esta interpolado o extrapolado. Mas fiable en los puntos 0 a 8.
    static constexpr float kT[3][11] = {
        { -4.10f, -13.15f, -22.20f, -26.91f, -31.63f, -37.85f, -44.08f, -47.88f, -51.69f, -54.35f, -57.02f },
        { -2.10f,  -9.80f, -17.50f, -21.75f, -26.00f, -31.80f, -37.60f, -42.95f, -48.30f, -53.65f, -59.00f },
        { 0.20f, -7.10f, -14.40f, -18.11f, -21.83f, -29.28f, -36.73f, -44.34f, -51.96f, -57.29f, -62.62f },
    };
    static constexpr float kR[3][11] = {
        { 2.11f, 2.11f, 2.11f, 2.06f, 2.02f, 2.05f, 2.09f, 2.60f, 3.11f, 3.36f, 3.62f },
        { 3.17f, 3.17f, 3.17f, 3.48f, 3.79f, 4.92f,  6.04f,  7.02f,  8.00f,  8.50f,  9.00f },
        { 7.26f, 7.26f, 7.26f, 8.04f, 8.82f, 10.79f, 12.77f, 14.25f, 15.74f, 16.48f, 17.23f },
    };
    static constexpr float kK[3][11] = {
        { 12.30f, 12.30f, 12.30f, 6.40f, 0.50f, 2.98f, 5.46f, 5.23f, 5.00f, 5.00f, 5.00f },
        {  3.00f,  3.00f,  3.00f,  5.65f,  8.30f,  6.00f,  3.50f,  4.30f,  5.10f,  5.05f,  5.00f },
        { 3.00f, 3.00f, 3.00f, 1.79f, 0.59f, 0.54f, 0.50f, 2.75f, 5.00f, 5.00f, 5.00f },
    };

    // ---- Attack: constante de tiempo (segundos) y ajuste de nivel (dB) --------
    // Medido en las 6 posiciones y en los 3 ratios (tono 1 kHz a -6 dBFS, threshold 4, release F).
    // El ajuste de nivel reproduce que con un attack lento el detector "ve" menos nivel.
    static constexpr float kAttackSec[3][6] = {
        { 0.000095f, 0.000309f, 0.002044f, 0.008100f, 0.023100f, 0.061900f },   // ratio 2
        { 0.000095f, 0.000295f, 0.000864f, 0.002500f, 0.008000f, 0.027200f },   // ratio 4
        { 0.000095f, 0.000295f, 0.000500f, 0.001850f, 0.006400f, 0.025900f },   // ratio 10
    };
    static constexpr float kAttackShiftDb[3][6] = {
        { 0.0f, -0.92f, -1.55f, -3.30f, -6.46f, -11.58f },   // ratio 2
        { 0.0f, -0.21f, -0.53f, -1.40f, -2.84f,  -5.56f },   // ratio 4
        { 1.62f, 1.57f,  1.38f,  1.02f,  0.35f,  -0.95f },   // ratio 10
    };

    // ---- Release: 4 posiciones medidas + Auto (dos etapas) --------------------
    static constexpr float kReleaseSec[4]  = { 0.103f, 0.140f, 0.250f, 0.447f };
    static constexpr float kAutoFastSec    = 0.047f;
    static constexpr float kAutoSlowSec    = 4.308f;   // medido solo hasta 3.5 s: la cola es una extrapolacion
    static constexpr float kAutoSlowWeight = 0.798f;

    // ---- Makeup (dB) por posicion 1..11, medido en 1, 3, 5, 7, 9 y 11 --------
    static constexpr float kMakeupDb[11] = { 0.0f, 1.7f, 3.4f, 5.2f, 7.0f, 8.8f, 10.6f, 12.4f, 14.2f, 15.4f, 16.6f };

    // ---- Detector y via de rizado (ajustados con los armonicos medidos) ------
    static constexpr float kRmsSec    = 0.0001f;   // ventana RMS muy corta: el original sigue la onda de cerca
    static constexpr float kRippleAmt = 0.026f;
    static constexpr float kRippleSec = 0.00022f;
    static constexpr float kDetBias   = 0.0082f;   // sesgo del detector: aporta armonicos pares
    static constexpr float kRefGrDb   = 11.0f;     // reduccion a la que se midio la distorsion
    static constexpr float kUnityDb   = -0.2f;     // el original baja ~0.2 dB sin comprimir

    // Parametros de la distorsion (se ajustan con las mediciones)
        // ---- Ruido y zumbido del hardware (medidos con entrada en silencio, makeup al minimo) ----
    // Ruido: 3 filtros de 1 polo en paralelo sobre ruido blanco (ajustados al espectro medido).
    // Nivel total ~ -101 dBFS con makeup al minimo; sube 0.97 dB por cada dB de makeup.
    constexpr int   kNumNoisePoles = 3;
    constexpr float kNoiseFc[3]   = { 30.0f, 1200.0f, 3500.0f };
    constexpr float kNoiseGain[3] = { 6.56e-5f, 3.37e-5f, 3.67e-6f };
    constexpr float kNoiseMkSlope = 0.97f;
    // Zumbido de red: 50 Hz y multiplos (amplitud pico, dBFS rms medidos: -123.3 -112.5 -124.4 -114.1 -117.0)
    constexpr int   kNumHum = 6;
    constexpr float kHumMul[6] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };
    constexpr float kHumAmp[6] = { 1.0e-6f, 3.35e-6f, 8.5e-7f, 2.78e-6f, 0.0f, 2.0e-6f };

    // ---- Distorsion propia del circuito (medida en bypass: armonicos 2..5 que suben ~6 dB/oct con la frecuencia) ----
    // Polinomio en u = x/0.316 (0.316 = -10 dBFS) seguido de un derivador (1 - z^-1) que da la subida con la frecuencia.
    inline float kCircC2 = 0.0f, kCircC3 = 0.0f, kCircC4 = 0.005185f, kCircC5 = 0.017067f;
    inline float kCircAlpha = 0.57f;   // 0 = antes del VCA (relativo constante), 1 = despues del VCA

    // ---- Distorsion que depende de la reduccion de ganancia (VCA 2180B) ----
    // Medida en el original con tonos de 1 kHz (ratio 2, 4 y 10; threshold 2, 4, 6 y 8; attack 2, release F).
    // En el original los armonicos (en dBc) suben de forma pareja con la reduccion de ganancia (unos 5 dB cada vez
    // que se duplica) y con el ratio (mas H2, H4 y H5 con 10:1). Esta tabla es la amplitud (relativa a la fundamental)
    // de H2, H3, H4 y H5 que hay que SUMAR a los que ya genera el modelo (circuito fijo, detector y rizado), segun la reduccion de ganancia.
static constexpr float kVcaG[8] = {2.0f, 4.0f, 7.0f, 11.0f, 16.0f, 23.0f, 33.0f, 48.0f};
static constexpr float kVcaC[3][4][8] = {
    { // ratio 2:1: H2, H3, H4, H5
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.001218f },
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000487f, 0.001567f, 0.002862f },
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000103f, 0.000205f, 0.000361f },
      { 0.000080f, 0.000175f, 0.000309f, 0.000479f, 0.000684f, 0.000963f, 0.001348f, 0.001909f },
    },
    { // ratio 4:1: H2, H3, H4, H5
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.001007f },
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.002386f },
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000053f, 0.000165f, 0.000273f, 0.000425f },
      { 0.000000f, 0.000142f, 0.000311f, 0.000506f, 0.000735f, 0.001043f, 0.001468f, 0.002086f },
    },
    { // ratio 10:1: H2, H3, H4, H5
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000888f, 0.001637f, 0.002494f },
      { 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.002786f, 0.005550f },
      { 0.000000f, 0.000000f, 0.000000f, 0.000206f, 0.000336f, 0.000472f, 0.000636f, 0.000856f },
      { 0.000044f, 0.000256f, 0.000487f, 0.000772f, 0.001115f, 0.001583f, 0.002236f, 0.003194f },
    },
};

struct Tuning
    {
        // Ajustados con mediciones del original a 50, 100, 200 Hz y 1 kHz (threshold 4, ratio 10)
        float a1 = 0.0f, tau1 = kRippleSec;            // via de rizado rapida (no se usa)
        float a2 = 3.7786f, tau2 = 0.03557f, tau3 = 0.15f; // via de rizado lenta (pasabanda, cae 6 dB/octava)
        float smax = 5.416f;                           // tope de la escala por reduccion
        float bias = 0.00742f, kb = 1.69552f;          // sesgo del detector (armonicos pares)
        float ks = 1.3468f;                            // exponente de la escala del rizado
        float rippleLimit = 1.0f;                      // tope (dB) del rizado lento: evita golpes al empezar a comprimir
        float hotCirc = 2.5f;                          // cuanto crece la distorsion del circuito en HOT (x(1+hotCirc))
        float circLPHz = 0.0f;                         // pasa-bajos (2 polos) de la distorsion del circuito: evita que en agudos sume nivel a la fundamental (0 = sin filtro)
        float tubeAmt = 0.80f;                         // fuerza del color tube en HOT (H2 relativo = tubeAmt * amplitud / 2)
        float cleanRmsLF = 0.0f;                       // ventana RMS extra (s) cuando el contenido es subgrave (clean adaptativo)
        float holdLF = 0.0f;                           // retencion extra (s) en el mismo caso
        float cleanRms = 0.0f;                         // ventana RMS extra (s) con Colour = 0; baja a 0 al llegar a original
        float holdSec = 0.025f;                        // retencion de picos del modo limpio
        float lpHz = 6000.0f;
        float circActive = 1.0f;                       // escala del circuito fijo con el compresor activo (en bypass vale 1)
        float vcaAmt = 0.85f;                          // escala global de la distorsion que depende de la reduccion de ganancia (0 = apagada)                          // ancho de banda de la ganancia (evita aliasing)
    };

    class Model
    {
    public:
        Tuning tune;
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            reset();
            update();
        }

        // Continuidad al pasar de stereo a dual mono (y al reves): copia la dinamica (reduccion de ganancia,
        // detector) sin tocar parametros ni ruido. Asi no hay salto de ganancia (pop) al cambiar de modo.
        void copyDynamicsFrom (const Model& o)
        {
            p = o.p; g1 = o.g1; g2 = o.g2; tl = o.tl; tl2 = o.tl2; tl3 = o.tl3;
            gl1 = o.gl1; gl2 = o.gl2; hold = o.hold; grNow = o.grNow;
            lf1 = o.lf1; lf2 = o.lf2; pLo = o.pLo; pAll = o.pAll; lfB = o.lfB;
            for (int c = 0; c < 2; ++c) copyChannelFrom (o, c, c);
        }
        void copyChannelFrom (const Model& o, int srcCh, int dstCh)
        {
            for (int k = 0; k < 3; ++k) hx[dstCh][k] = o.hx[srcCh][k];
            ePrev[dstCh] = o.ePrev[srcCh]; cLp1[dstCh] = o.cLp1[srcCh]; cLp2[dstCh] = o.cLp2[srcCh]; tubeX[dstCh] = o.tubeX[srcCh]; tubeY[dstCh] = o.tubeY[srcCh];
            vEnv[dstCh] = o.vEnv[srcCh]; vHx[dstCh] = o.vHx[srcCh]; vHy[dstCh] = o.vHy[srcCh];
        }

        void reset()
        {
            for (auto& h : hx) h[0] = h[1] = h[2] = 0.0f;
            p = 0.0f; g1 = g2 = tl = tl2 = tl3 = 0.0f; gl1 = gl2 = hold = 0.0f; grNow = 0.0f;
            lf1 = lf2 = pLo = pAll = lfB = 0.0f; lfCnt = 0;
            for (auto& c : nz) for (auto& v : c) v = 0.0f;
            ePrev[0] = ePrev[1] = 0.0f; cLp1[0] = cLp1[1] = cLp2[0] = cLp2[1] = 0.0f; tubeX[0] = tubeX[1] = tubeY[0] = tubeY[1] = 0.0f; vEnv[0] = vEnv[1] = vHx[0] = vHx[1] = vHy[0] = vHy[1] = 0.0f; rngState[0] = baseSeed; rngState[1] = baseSeed * 747796405u + 2891336453u; humPh = 0.0;
        }

        // Threshold continuo: 0..10 (las curvas medidas estan en los enteros; entre ellos se interpola)
        void setThreshold (float pos)
        {
            pos = std::min (std::max (pos, 0.0f), (float) (kNumThreshold - 1));
            if (pos != thrPos) { thrPos = pos; dirty = true; }
        }
        void setRatio     (int i) { rat = clampi (i, 0, kNumRatio - 1);     dirty = true; }
        void setAttack    (int i) { att = clampi (i, 0, kNumAttack - 1);    dirty = true; }
        void setRelease   (int i) { rel = clampi (i, 0, kNumRelease - 1);   dirty = true; }
        // Makeup continuo: 0..10 (indice; entre posiciones se interpola en dB)
        void setMakeup (float pos)
        {
            pos = std::min (std::max (pos, 0.0f), (float) (kNumMakeup - 1));
            if (pos != mkPos) { mkPos = pos; dirty = true; }
        }
        // Makeup en dB (0 a 16.6): se convierte a la posicion equivalente de la tabla medida
        void setMakeupDb (float db)
        {
            db = std::min (std::max (db, 0.0f), kMakeupDb[kNumMakeup - 1]);
            int i = 0;
            while (i < kNumMakeup - 2 && db > kMakeupDb[i + 1]) ++i;
            const float span = kMakeupDb[i + 1] - kMakeupDb[i];
            setMakeup ((float) i + (span > 0.0f ? (db - kMakeupDb[i]) / span : 0.0f));
        }
        void applyTuning() { dirty = true; }

        // Color: 0 = limpio (sin la distorsion del original), 1 = original (como el hardware).
        // Escala el sesgo del detector y las vias de rizado; la compresion no cambia.
        // Por encima de 1 ("hot") se exagera la distorsion armonica del circuito (con c = 2: H2 dominante tipo tube y pocos impares agudos);
        // el rizado, el sesgo y el ruido no pasan de su valor original.
        void setColour (float c)
        {
            c = std::min (std::max (c, 0.0f), 2.0f);
            if (std::min (c, 1.0f) != colour) dirty = true;
            colour = std::min (c, 1.0f);
            hot = std::max (c - 1.0f, 0.0f);
        }

        // Bypass del original: la senal pasa por el circuito pero el sidechain no actua (sin compresion)
        void setSidechainOff (bool b) { if (b != scOff) { scOff = b; dirty = true; } }
        void setCircuit (float k) { circScale = k; }
        // Semilla del ruido (para que dos canales independientes no tengan el mismo ruido)
        void setNoiseSeed (unsigned int seed) { baseSeed = seed ? seed : 1u; }
        void setNoiseEnabled (bool b) { noiseEnabled = b; }

        void setInputGainDb (float db) { inGain = std::pow (10.0f, db / 20.0f); }

        float getGainReductionDb() const { return scOff ? 0.0f : grNow; }

        // Procesa en el sitio. data[c][n], numCh = 1 o 2.
        void process (float* const* data, int numCh, int numSamples)
        {
            if (dirty) update();
            noiseAmp = noiseEnabled ? colour * noiseMk : 0.0f;
            if (numCh <= 0) return;

            const float invCh = 1.0f / (float) numCh;

            for (int n = 0; n < numSamples; ++n)
            {
                // La distorsion del original crece con la reduccion de ganancia:
                // sesgo y via de rizado se escalan con ella (maximo a partir de kRefGrDb).
                const float s  = (tune.ks == 1.0f) ? std::min (tune.smax, grNow * (1.0f / kRefGrDb))
                                                   : std::min (tune.smax, std::pow (grNow * (1.0f / kRefGrDb), tune.ks));
                const float sb = (tune.kb == 1.0f) ? std::min (1.0f, grNow * (1.0f / kRefGrDb))
                                                   : std::pow (std::min (1.0f, grNow * (1.0f / kRefGrDb)), tune.kb);

                // Clean adaptativo: si la energia esta sobre todo en el subgrave (< ~60 Hz) el rizado de la ganancia
                // cae en los armonicos que se oyen, asi que la ventana RMS y la retencion se alargan solo en ese caso.
                if (adaptLF)
                {
                    float xm = 0.0f;
                    for (int c = 0; c < numCh; ++c) xm += data[c][n] * inGain;
                    xm *= invCh;
                    lf1 += aLF * (xm - lf1);
                    lf2 += aLF * (lf1 - lf2);
                    pLo  += aLP * (lf2 * lf2 - pLo);
                    pAll += aLP * (xm * xm - pAll);
                    if ((++lfCnt & 31) == 0)
                    {
                        lfB = std::min (1.0f, 1.4f * pLo / (pAll + 1.0e-12f));
                        cm = coeff (kRmsSec + (1.0f - colour) * (tune.cleanRms + lfB * tune.cleanRmsLF));
                        ch = coeff (tune.holdSec + lfB * tune.holdLF);
                    }
                }

                // Toda la cadena del sidechain (detector, logaritmo, curva, suavizados) corre
                // sobremuestreada x4, con la senal interpolada (Catmull-Rom). Asi la parte no
                // lineal no genera aliasing (se veia como lineas extra en el espectro).
                // El sidechain va 1 muestra retrasado (21 us a 48 kHz).
                for (int k = 1; k <= kDetOS; ++k)
                {
                    const float tt = (float) k * (1.0f / (float) kDetOS);
                    float pw = 0.0f;
                    for (int c = 0; c < numCh; ++c)
                    {
                        const float y0 = hx[c][2], y1 = hx[c][1], y2 = hx[c][0], y3 = data[c][n] * inGain;
                        const float c1 = 0.5f * (y2 - y0);
                        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
                        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                        const float xi = ((c3 * tt + c2) * tt + c1) * tt + y1 + tune.bias * colour * sb;
                        pw += xi * xi;
                    }
                    p = pw * invCh * (1.0f - cm) + cm * p;

                    const float level = 10.0f * std::log10 (p + 1.0e-18f) + shift;
                    const float t = curve (level);

                    g1 = t + ((t > g1) ? ca : c1) * (g1 - t);
                    g2 = t + ((t > g2) ? ca : c2) * (g2 - t);
                    const float g = (1.0f - w) * g1 + w * g2;

                    tl  = t + cf  * (tl  - t);
                    tl2 = t + cf2 * (tl2 - t);
                    tl3 = tl2 + cf3 * (tl3 - tl2);
                    float rip2 = tune.a2 * s * (tl2 - tl3);
                    if (tune.rippleLimit > 0.0f)
                        rip2 = tune.rippleLimit * std::tanh (rip2 * (1.0f / tune.rippleLimit));
                    float go = g + colour * (tune.a1 * s * (tl - g) + rip2);
                    if (go < 0.0f) go = 0.0f;
                    grNow = go;

                    // Modo limpio: se retiene el pico de la reduccion para quitar el rizado
                    // dentro del ciclo (los armonicos que mete la compresion rapida en graves)
                    hold = (go > hold) ? go : go + ch * (hold - go);
                    go += (1.0f - colour) * (hold - go);

                    // Ganancia limitada en banda (2 polos): al tomar una de cada 4 muestras
                    // no se pliega nada y el producto con la senal no supera Nyquist
                    gl1 += clp * (go  - gl1);
                    gl2 += clp * (gl1 - gl2);
                }
                for (int c = 0; c < numCh; ++c)
                {
                    hx[c][2] = hx[c][1];
                    hx[c][1] = hx[c][0];
                    hx[c][0] = data[c][n] * inGain;
                }

                const float gv = scOff ? 1.0f : std::exp (-gl2 * 0.11512925f);   // ln(10)/20
                const float gain = gv * outGain;
                const float ga = std::pow (gv, kCircAlpha);
                const float cAmp = (colour + tune.hotCirc * hot) * circScale * (scOff ? 1.0f : tune.circActive) * outGain * gv / ga;
                float vc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                if (! scOff && colour > 0.0f && tune.vcaAmt > 0.0f) vcaCoef (grNow, colour * tune.vcaAmt * (1.0f - lfB), vc);
                // Ruido de fondo y zumbido del hardware (medidos en el Gyraf). Solo con Colour > 0;
                // crecen 1:1 con el makeup, como en el original.
                float hum = 0.0f;
                if (noiseAmp > 0.0f)
                {
                    for (int k = 0; k < kNumHum; ++k)
                    {
                        hum += kHumAmp[k] * (float) std::sin (humPh * kHumMul[k]);
                    }
                    humPh += humInc; if (humPh > 6.283185307179586) humPh -= 6.283185307179586;
                }
                for (int c = 0; c < numCh; ++c)
                {
                    const float xin = data[c][n] * inGain;
                    float y = xin * gain;
                    {
                        const float u0 = xin * ga * 3.1645570f;   // 1/0.316
                        // Limite suave: la distorsion crece con el nivel hasta ~ -10 dBFS y luego se aplana
                        // (sin esto el polinomio explota con senales fuertes y satura).
                        const float q = u0 * u0 * 0.5917f;       // (u0/1.3)^2
                        const float u = u0 / std::sqrt (std::cbrt (1.0f + q * q * q));
                        const float u2 = u * u;
                        const float e = u2 * (kCircC2 + u * (kCircC3 + u * (kCircC4 + u * kCircC5)));
                        float dc = e - ePrev[c];
                        if (aCirc < 1.0f) { cLp1[c] += aCirc * (dc - cLp1[c]); cLp2[c] += aCirc * (cLp1[c] - cLp2[c]); dc = cLp2[c]; }
                        y += cAmp * dc;
                        ePrev[c] = e;
                    }
                    // Distorsion del VCA que crece con la reduccion de ganancia: terminos de Chebyshev (cada uno da un solo armonico)
                    // sobre la senal normalizada por su envolvente, asi el nivel en dBc no depende del volumen de entrada.
                    if (vc[0] + vc[1] + vc[2] + vc[3] > 0.0f)
                    {
                        const float ay = std::fabs (y);
                        vEnv[c] = (ay > vEnv[c]) ? ay + vAA * (vEnv[c] - ay) : ay + vAR * (vEnv[c] - ay);
                        const float e = vEnv[c];
                        if (e > 1.0e-7f)
                        {
                            const float u = std::min (1.0f, std::max (-1.0f, y / e));
                            const float u2 = u * u, u3 = u2 * u, u4 = u2 * u2, u5 = u4 * u;
                            const float d = e * (vc[0] * (2.0f * u2 - 1.0f) + vc[1] * (4.0f * u3 - 3.0f * u)
                                                 + vc[2] * (8.0f * u4 - 8.0f * u2 + 1.0f) + vc[3] * (16.0f * u5 - 20.0f * u3 + 5.0f * u));
                            vHy[c] = d - vHx[c] + vRdc * vHy[c];   // bloqueo de continua
                            vHx[c] = d;
                            y += vHy[c];
                        }
                    }
                    // Color "tube" (solo de ORIGINAL hacia HOT): termino cuadratico = armonicos pares (H2, H4...),
                    // tambien en graves (50 Hz -> 100 Hz); crece con el nivel como una valvula. Se le quita la continua.
                    if (hot > 0.0f)
                    {
                        const float xt = y * (hot * tune.tubeAmt);
                        const float sq = xt * y;
                        tubeY[c] = sq - tubeX[c] + 0.9995f * tubeY[c];
                        tubeX[c] = sq;
                        y += tubeY[c];
                    }
                    if (noiseAmp > 0.0f)
                    {
                        rngState[c] ^= rngState[c] << 13; rngState[c] ^= rngState[c] >> 17; rngState[c] ^= rngState[c] << 5;
                        const float white = (float) (int) rngState[c] * (1.0f / 2147483648.0f);
                        float acc = 0.0f;
                        for (int k = 0; k < kNumNoisePoles; ++k)
                        {
                            nz[c][k] += nzA[k] * (white - nz[c][k]);
                            acc += kNoiseGain[k] * nz[c][k];
                        }
                        y += noiseAmp * (acc * noiseSr + hum);
                    }
                    data[c][n] = y;
                }
            }
        }

    private:
        // Amplitudes de H2..H5 de la distorsion del VCA para una reduccion de ganancia dada (dB), segun el ratio
        void vcaCoef (float gr, float scale, float* c) const
        {
            if (gr <= 0.0f) return;
            for (int h = 0; h < 4; ++h)
            {
                const float* t = kVcaC[rat][h];
                float v;
                if (gr <= kVcaG[0])       v = t[0] * (gr / kVcaG[0]);
                else if (gr >= kVcaG[7])  v = t[7] * std::pow (std::min (gr, 70.0f) / kVcaG[7], 0.9f);
                else
                {
                    int i = 0; while (i < 6 && gr > kVcaG[i + 1]) ++i;
                    v = t[i] + (t[i + 1] - t[i]) * (gr - kVcaG[i]) / (kVcaG[i + 1] - kVcaG[i]);
                }
                c[h] = v * scale;
            }
        }

        static int clampi (int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

        float curve (float level) const
        {
            const float over = level - cT;
            const float s = 1.0f / cR - 1.0f;
            float g;
            if (2.0f * over < -cK)                   g = 0.0f;
            else if (2.0f * std::fabs (over) <= cK)  g = s * (over + cK * 0.5f) * (over + cK * 0.5f) / (2.0f * cK);
            else                                     g = s * over;
            return -g;
        }

        float coeff (float seconds) const { return std::exp (-1.0f / (seconds * (float) sr * (float) kDetOS)); }

        void update()
        {
            const int   i0 = std::min ((int) thrPos, kNumThreshold - 2);
            const float fr = thrPos - (float) i0;
            cT = kT[rat][i0] + fr * (kT[rat][i0 + 1] - kT[rat][i0]);
            cR = kR[rat][i0] + fr * (kR[rat][i0 + 1] - kR[rat][i0]);
            cK = kK[rat][i0] + fr * (kK[rat][i0 + 1] - kK[rat][i0]);

            cm = coeff (kRmsSec + (1.0f - colour) * (tune.cleanRms + lfB * tune.cleanRmsLF));
            adaptLF = (tune.cleanRmsLF > 0.0f || tune.holdLF > 0.0f);
            aCirc = (tune.circLPHz > 0.0f) ? 1.0f - std::exp (-6.2831853f * tune.circLPHz / (float) sr) : 1.0f;
            aLF = 1.0f - std::exp (-6.2831853f * 60.0f / (float) sr);
            aLP = 1.0f - std::exp (-1.0f / (0.15f * (float) sr));
            ca = coeff (kAttackSec[rat][att]);
            shift = kAttackShiftDb[rat][att];

            if (rel < 4) { c1 = c2 = coeff (kReleaseSec[rel]); w = 0.0f; }
            else         { c1 = coeff (kAutoFastSec); c2 = coeff (kAutoSlowSec); w = kAutoSlowWeight; }

            ch = coeff (tune.holdSec + lfB * tune.holdLF);
            clp = 1.0f - std::exp (-6.2831853f * tune.lpHz / ((float) sr * (float) kDetOS));
            cf = coeff (tune.tau1); cf2 = coeff (tune.tau2); cf3 = coeff (tune.tau3);
            const int   m0 = std::min ((int) mkPos, kNumMakeup - 2);
            const float mf = mkPos - (float) m0;
            const float mkDb = kMakeupDb[m0] + mf * (kMakeupDb[m0 + 1] - kMakeupDb[m0]);
            // En bypass no se aplica el makeup (la senal sale a nivel unitario, sin saturar)
            const float mkEff = scOff ? 0.0f : mkDb;
            outGain = std::pow (10.0f, (mkEff + kUnityDb) / 20.0f);
            noiseMk = std::pow (10.0f, (kNoiseMkSlope * mkEff) / 20.0f);
            for (int k = 0; k < kNumNoisePoles; ++k)
                nzA[k] = 1.0f - std::exp (-6.2831853f * kNoiseFc[k] / (float) sr);
            noiseSr = std::sqrt ((float) sr / 48000.0f);
            humInc = 6.283185307179586 * 50.0 / sr;
            vAA = std::exp (-1.0f / (0.00005f * (float) sr)); vAR = std::exp (-1.0f / (0.06f * (float) sr)); vRdc = std::exp (-6.2831853f * 8.0f / (float) sr);
            dirty = false;
        }

        double sr = 48000.0;
        float thrPos = 2.0f;
        int rat = 1, att = 1, rel = 0;
        float mkPos = 0.0f;
        bool dirty = true;
        float inGain = 1.0f, outGain = 1.0f;

        float cT = -17.5f, cR = 3.17f, cK = 3.0f;
        float clp = 1.0f, gl1 = 0.0f, gl2 = 0.0f, ch = 0.0f, hold = 0.0f;
        float hx[2][3] = {};
        float colour = 1.0f, hot = 0.0f;
        bool scOff = false;
        float ePrev[2] = { 0.0f, 0.0f };
        float cLp1[2] = { 0.0f, 0.0f }, cLp2[2] = { 0.0f, 0.0f };   // filtro de la distorsion del circuito
        float aCirc = 1.0f;
        float lf1 = 0.0f, lf2 = 0.0f, pLo = 0.0f, pAll = 0.0f, lfB = 0.0f, aLF = 0.0f, aLP = 0.0f;   // estimador de contenido subgrave
        int lfCnt = 0; bool adaptLF = false;
        float tubeX[2] = { 0.0f, 0.0f }, tubeY[2] = { 0.0f, 0.0f };   // bloqueo de continua de la etapa tube
        float circScale = 1.0f;
        float vEnv[2] = { 0.0f, 0.0f }, vHx[2] = { 0.0f, 0.0f }, vHy[2] = { 0.0f, 0.0f };   // etapa de distorsion del VCA
        float vAA = 0.0f, vAR = 0.0f, vRdc = 0.0f;
        float noiseAmp = 0.0f, noiseMk = 1.0f, noiseSr = 1.0f;
        bool noiseEnabled = false;
        float nzA[3] = { 0.0f, 0.0f, 0.0f };
        float nz[2][3] = {};
        unsigned int baseSeed = 0x1234567u;
        unsigned int rngState[2] = { 0x1234567u, 0x9e3779b9u };
        double humPh = 0.0, humInc = 0.0;
        float cm = 0.0f, ca = 0.0f, c1 = 0.0f, c2 = 0.0f, cf = 0.0f, cf2 = 0.0f, cf3 = 0.0f, w = 0.0f, shift = 0.0f;

        float p = 0.0f, g1 = 0.0f, g2 = 0.0f, tl = 0.0f, tl2 = 0.0f, tl3 = 0.0f, grNow = 0.0f;
    };
}
