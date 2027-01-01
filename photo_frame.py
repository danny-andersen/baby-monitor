import os
import random

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtGui import QPixmap
from PyQt6.QtWidgets import QLabel


class PhotoFrame(QLabel):

    def __init__(self, folder, interval=5000, parent=None):
        super().__init__(parent)

        self.folder = folder
        self.interval = interval
        self.images = []
        self.image_index = 0
        self.current_image = None

        self.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.setStyleSheet("background-color: black;")

        self.timer = QTimer(self)
        self.timer.setInterval(interval)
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
        if not self.images:
            self.setText("No pictures available")
            return

        self.timer.start()
        self.next_image()

    def stop(self):
        self.timer.stop()

    def next_image(self):

        if not self.images:
            return

        if self.image_index >= len(self.images):
            random.shuffle(self.images)
            self.image_index = 0

        self.current_image = QPixmap(
            self.images[self.image_index]
        )

        self.image_index += 1

        self.update_image()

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