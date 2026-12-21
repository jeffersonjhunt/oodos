# Trademarks

One Off Endeavors, OOCS, OO-1, OO-2, OODOS, OOFS, OOBASIC, OOGS, OOGUI, OO-AP, OOCC, One Off Emulator, and their logos and livery,
are trademarks of One Off Endeavors, LLC. They are not covered by the MIT License and may not be used without express
written permission from One Off Endeavors, LLC, except to refer accurately to these projects. A modified version may
not use these names or logos.

## The livery

The OOCS livery (the products' plates and icons, kept in the oocs repository's `livery/`) is Copyright © Jefferson J.
Hunt (One Off Endeavors). **All rights reserved.** No licence to use, copy, modify or distribute it, or any image
made from it, is granted by the MIT licence or by anything else in this repository.

In this repository that covers:

- `oodos2/card/logo.six`, the OO-2 plate (the livery's 48-pixel `oo2-48.png`) as a sixel image, which the card
  carries as `/System/LOGO.SIX` and the shell draws at the boot;
- `oodos2/card/picture.six`, the OO-2 plate (the livery's 128-pixel `oo2-128.png`) as a sixel image, which the card
  carries as `PICTURE.SIX`;
- the same images on any card built from them.

The shell's code that draws the plates is MIT, as the rest of the repository; the plate it draws is not. A fork
replaces the images, or leaves `LOGO.SIX` off its card, which then boots with no plates.
