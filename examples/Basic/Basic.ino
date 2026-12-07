// FaceExpressions (c) 2026 Luis Llamas, www.luisllamas.es. Apache License 2.0.
// The smallest sketch: a living face. Button A: next expression. Button B: blink.
#include <M5Unified.h>
#include <FaceExpressions.h>
#include <FaceExpressionsM5.h>

faces::Face face;
faces::M5Screen screen(M5.Display);
uint8_t expression = 0;

void setup() {
    M5.begin();
    M5.Display.setRotation(1); // landscape
    if (!screen.begin()) {
        M5.Display.println("Not enough RAM for the frame buffer");
        while (true) delay(1000);
    }
}

void loop() {
    M5.update();
    if (M5.BtnA.wasPressed()) {
        expression = (expression + 1) % uint8_t(faces::Expression::Count);
        face.setExpression(faces::Expression(expression));
    }
    if (M5.BtnB.wasPressed()) face.blink();

    face.updateMicros(micros()); // animation follows real time, at any frame rate
    screen.draw(face);
}
