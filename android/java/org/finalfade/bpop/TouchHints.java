package org.finalfade.bpop;

/** AB2P tutorial blocks and the page currently shown by the game's text panel. */
final class TouchHints {
    private TouchHints() {}
    static String message(int code) {
        if (code < 100) return "";
        int page=code%100;
        switch (code/100-1) {
            case 0: return page<3 ? "Tap the lower screen to continue." :
                "Tap the upper screen to enlarge it. Tap again to return.";
            case 1: return "Drag with two fingers to scroll the map. Or tap Pan and hold near an edge.";
            case 2: return page==0 ? "Drag with two fingers to scroll. Check the minimap above." :
                "Tap the upper screen to enlarge it. Tap again to return.";
            case 3: return "Swipe left or right on the upper screen to change pages.";
            case 4: case 5: return "Tap Inspect, then tap a unit or terrain. Tap Inspect again to finish.";
            case 6:
                if (page==0) return "Keep Inspect on. Tap the same unit again to cycle ranges.";
                if (page==1) return "Swipe across the upper screen to see more unit details.";
                return "Turn Inspect off before moving units.";
            case 7: return page==6 ? "Tap the check mark when your units are ready." :
                "Drag units to highlighted squares. Tap the check mark to finish.";
            case 8:
                if (page<3) return "Tap a card to read its details on the upper screen.";
                if (page<5) return "Start dragging a card to reveal the available actions.";
                return "Drag a card onto Give Orders and lift your finger.";
            case 9: return "Drag the card onto Preview Effect or Play Effect, then lift.";
            case 14: case 15: return "Tap a card and check its discard or removal rule above.";
            case 16: return "Choose another card, or tap the double arrows to pass.";
            case 17: return "Tap another card with an available effect or order.";
            case 18: case 20: return "Tap the double arrows to pass your turn.";
            case 19: return "Tap Next unit on the toolbar to select a ready unit.";
            case 21:
                if (page<3) return "Tap a unit to see where it can move.";
                if (page==3) return "Tap a destination, then tap the footprints to move or the hand to stay.";
                return "Tap the in-game X to cancel. The double arrows end your turn.";
            case 24: case 25: case 26: return "Tap the facing arrow to rotate the unit. Watch its direction marker.";
            case 27: return page<4 ? "Tap a target and check the battle forecast on the upper screen." :
                "Tap the melee icon to attack or the in-game X to cancel.";
            case 28: return page<=2 ? "Tap Inspect, then tap the missile unit repeatedly to see missile range." :
                "Turn off Inspect. Tap an eligible target, then tap Shoot.";
            case 29: case 30: case 31: case 35: case 36:
                return "Tap Inspect, then tap a unit to check its status. Tap Inspect again to exit.";
            case 32: case 33: return "Use two fingers to scroll and check the space behind the defender.";
            case 34: return "Tap Inspect, then tap your general to check their status.";
            case 37: return "Swipe across the upper screen to find the mission objectives.";
            case 38: return "Tap the lower screen to continue to the new hour.";
            case 39: return "Drag unwanted cards to the Discard box and lift.";
            case 40: return "Tap the lower screen to continue through the battle results.";
            case 41: return "Tap Manage Deck in the game menu to review your cards.";
            case 42: return page==0 ? "Tap the lower screen to continue." :
                "Tap a valid target or a ready unit for orders.";
            default: return ""; // Six unused entries in the original lesson table.
        }
    }
}
