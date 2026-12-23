// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause

// Plays and pauses the banner video of the landing page on a click, or on Enter or Space.
document.addEventListener("DOMContentLoaded", () => {
  for (const player of document.querySelectorAll(".landing-banner")) {
    const videos = Array.from(player.querySelectorAll("video"));
    const toggle = () => {
      const running = videos.find((video) => !video.paused);
      for (const video of videos) {
        video.pause();
      }
      if (running === undefined) {
        const visible = videos.find((video) => video.offsetParent !== null) || videos[0];
        visible.play();
      }
      player.classList.toggle("playing", running === undefined);
    };
    player.addEventListener("click", toggle);
    player.addEventListener("keydown", (event) => {
      if (event.key === "Enter" || event.key === " ") {
        event.preventDefault();
        toggle();
      }
    });
  }
});
