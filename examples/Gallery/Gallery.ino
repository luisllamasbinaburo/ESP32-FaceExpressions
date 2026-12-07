// FaceExpressions (c) 2026 Luis Llamas, www.luisllamas.es. Apache License 2.0.
// Every expression, one after another, with its name and the frame rate.
// Button A: next expression (stops the tour). Button B: resume tour / change theme.
#include <M5Unified.h>
#include <FaceExpressions.h>
#include <FaceExpressionsM5.h>

faces::Face face;
faces::M5Screen screen(M5.Display);

const faces::Theme themes[] = {faces::Theme::paper(), faces::Theme::night(), faces::Theme::neon(), faces::Theme::candy()};
uint8_t theme = 0, expression = 0;
bool tour = true;
uint32_t lastChange = 0, lastReport = 0;

void showNext() {
    expression = (expression + 1) % uint8_t(faces::Expression::Count);
    face.setExpression(faces::Expression(expression));
    lastChange = millis();
}

void setup() {
    M5.begin();
    Serial.begin(115200);
    M5.Display.setRotation(1);
    if (!screen.begin()) {
        M5.Display.println("Not enough RAM for the frame buffer");
        while (true) delay(1000);
    }
    Serial.printf("Double buffer: %s\n", screen.isDoubleBuffered() ? "yes" : "no");
}

void loop() {
    M5.update();
    if (M5.BtnA.wasPressed()) { tour = false; showNext(); }
    if (M5.BtnB.wasPressed()) {
        if (tour) theme = (theme + 1) % 4;
        tour = true;
    }
    if (tour && millis() - lastChange > 2500) showNext();

    face.updateMicros(micros());
    const uint32_t start = micros();
    screen.render(face, themes[theme]);
    const uint32_t renderUs = micros() - start;

    M5Canvas& canvas = screen.canvas(); // overlay on top of the face
    canvas.setTextDatum(bottom_center);
    canvas.setTextColor(themes[theme].ink);
    canvas.drawString(faces::expressionName(face.expression()), canvas.width() / 2, canvas.height() - 2);
    screen.present();

    if (millis() - lastReport > 2000) {
        lastReport = millis();
        Serial.printf("%.1f fps, render %lu us\n", screen.fps(), (unsigned long)renderUs);
    }
}
