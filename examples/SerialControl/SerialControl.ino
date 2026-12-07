// FaceExpressions (c) 2026 Luis Llamas, www.luisllamas.es. Apache License 2.0.
// Drive the face from a PC or another board: send a line over Serial (115200).
//   happy          change expression (any name from the list, any case)
//   look 0.5 -0.2  look somewhere (-1..1), "look" alone to look around again
//   blink          blink
//   list           print all expressions
#include <M5Unified.h>
#include <FaceExpressions.h>
#include <FaceExpressionsM5.h>

faces::Face face;
faces::M5Screen screen(M5.Display);
char line[48];
uint8_t length = 0;

void command(char* text) {
    faces::Expression expression;
    float x, y;
    if (faces::expressionFromName(text, expression)) face.setExpression(expression);
    else if (strcmp(text, "blink") == 0) face.blink();
    else if (sscanf(text, "look %f %f", &x, &y) == 2) face.lookAt(x, y);
    else if (strcmp(text, "look") == 0) face.setLookAround(true);
    else if (strcmp(text, "list") == 0) {
        for (uint8_t i = 0; i < uint8_t(faces::Expression::Count); ++i) Serial.println(faces::expressionName(faces::Expression(i)));
    } else Serial.printf("Unknown: %s\n", text);
}

void setup() {
    M5.begin();
    Serial.begin(115200);
    M5.Display.setRotation(1);
    if (!screen.begin()) while (true) delay(1000);
    Serial.println("Type an expression name, 'look x y', 'blink' or 'list'");
}

void loop() {
    M5.update();
    while (Serial.available()) { // never blocks the animation
        const char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (length) { line[length] = 0; command(line); length = 0; }
        } else if (length < sizeof(line) - 1) line[length++] = c;
    }
    face.updateMicros(micros());
    screen.draw(face);
}
