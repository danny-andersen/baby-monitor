
import os
import random

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QPixmap, QImageReader
from PyQt6.QtWidgets import QLabel


class PhotoFrame(QLabel):

    def __init__(self, folder, interval=5000, parent=None):
        super().__init__(parent)

        self.folder = folder
        self.interval = interval
        self.images = []
        self.image_index = 0
        self.current_image = None
        self.running = False

        self.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.setStyleSheet("background-color: black;")

        self.timer = QTimer(self)
        self.timer.setSingleShot(True)
        self.timer.timeout.connect(self.next_image)

        self.load_images()

    def load_images(self):
        extensions = (".jpg", ".jpeg")

        self.images = [
            os.path.join(self.folder, f)
            for f in os.listdir(self.folder)
            if f.lower().endswith(extensions)
            and os.path.isfile(os.path.join(self.folder, f))
        ]

        random.shuffle(self.images)
        self.image_index = 0

    def start(self):
        if self.running:
            return

        self.running = True

        if not self.images:
            self.setText("No pictures available")
            return

        self.next_image()

    def stop(self):
        self.running = False
        self.timer.stop()

    def next_image(self):

        if not self.running or not self.images:
            return

        if self.image_index >= len(self.images):
            random.shuffle(self.images)
            self.image_index = 0

        filename = self.images[self.image_index]
        self.image_index += 1

        reader = QImageReader(filename)
        reader.setAutoTransform(True)

        image = reader.read()

        if image.isNull():
            print(f"Failed to load image: {filename}: {reader.errorString()}")
            self.timer.start(100)
            return

        pixmap = QPixmap.fromImage(image)

        if pixmap.isNull():
            print(f"Unable to load image: {filename}")
            self.timer.start(100)
            return

        self.current_image = pixmap
        self.update_image()

        print(f"Photo frame: {filename}")

        # Schedule next image 5 seconds from now
        self.timer.start(self.interval)

    def update_image(self):
        if self.current_image is None:
            return

        self.setPixmap(
            self.current_image.scaled(
                self.size(),
                Qt.AspectRatioMode.KeepAspectRatio,
                Qt.TransformationMode.SmoothTransformation
            )
        )

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self.update_image()
