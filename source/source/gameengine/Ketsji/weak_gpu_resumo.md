Simulador de GPU fraca — versão resumida (OpenGL)

Ideia: medir quanto a GPU leva por frame e gastar (N-1)x isso desenhando
uma passada de tela cheia que não altera a imagem.

1) Fragment shader de custo fixo por pixel:

    uniform int iterations;
    void main() {
        float a = fract(gl_FragCoord.x * 0.0137 + gl_FragCoord.y * 0.0071);
        for (int i = 0; i < iterations; i++)
            a = fract(sin(a * 12.9898 + float(i) * 0.731) * 43758.5453);
        gl_FragColor = vec4(a);   // o blend descarta isso
    }

2) Todo frame (3 queries de timestamp, resultado lido 2 frames depois p/ não travar):

    // início do frame
    glQueryCounter(q[0], GL_TIMESTAMP);

    // ... render normal ...

    glQueryCounter(q[1], GL_TIMESTAMP);          // fim do render

    glEnable(GL_BLEND);
    glBlendFunc(GL_ZERO, GL_ONE);                // mantém a imagem
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    int left = (int)iterations;
    while (left > 0) {                           // várias passadas curtas
        int n = min(left, 512);                  // (evita watchdog do driver)
        glUniform1i(loc, n);
        drawFullscreenQuad();
        left -= n;
    }
    // restaura blend/depth

    glQueryCounter(q[2], GL_TIMESTAMP);          // fim do "burn"

3) Ajuste automático (quando o resultado de um frame antigo estiver pronto):

    frameMs = (t1 - t0) * 1e-6;                  // tempo real da GPU
    burnMs  = (t2 - t1) * 1e-6;                  // tempo gasto no burn
    targetMs = frameMs * (N - 1);                // N = fator (ex.: 8)
    wanted = targetMs / (burnMs / iterations);   // custo de 1 iteração
    iterations = iterations * 0.8 + wanted * 0.2;   // suaviza

Precisa de GL_ARB_timer_query. Com isso FPS, resolução dinâmica etc.
reagem como numa GPU N vezes mais lenta.
