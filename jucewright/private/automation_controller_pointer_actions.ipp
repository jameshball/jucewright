        juce::var click (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            juce::ModifierKeys keyboardModifiers;
            if (!parsePointerModifiers(params, keyboardModifiers)) {
                return error("invalid_modifiers", "modifiers must be a comma-separated string of shift, ctrl, alt, cmd.");
            }

            auto resolution = resolveTarget (params, true, true);

            if (!resolution.error.isVoid())
                return resolution.error;

            const auto buttonName = getString (params, "button", "left");
            juce::ModifierKeys buttonModifiers;

            if (!parseMouseButton (buttonName, buttonModifiers))
                return error ("invalid_button", "Unknown mouse button: " + buttonName);

            const auto clickCount = getInt (params, "clickCount", 1);

            if (clickCount < 1)
                return error ("invalid_click_count", "clickCount must be at least 1.");

            auto* target = resolution.component;
            buttonModifiers = buttonModifiers.withFlags(keyboardModifiers.getRawFlags());
            const auto canUseSemanticClick = keyboardModifiers.getRawFlags() == 0 && buttonName == "left" && clickCount == 1 && !hasClickPosition (params);
            auto validationError = validateInputTarget (*target, params);
            if (!validationError.isVoid())
                return validationError;

            if (isTrial (params))
                return actionabilityResult (*target);

            juce::Point<float> localPoint;

            if (auto pointError = localClickPoint (*target, params, localPoint); !pointError.isVoid())
                return pointError;

            if (auto* button = dynamic_cast<juce::Button*> (target))
            {
                if (canUseSemanticClick)
                {
                    button->triggerClick();
                    return snapshotAfterAction();
                }
            }

            if (canUseSemanticClick)
            {
                if (auto* menuBar = dynamic_cast<juce::MenuBarComponent*> (target->getParentComponent()))
                {
                    const auto menuIndex = menuBar->getIndexOfChildComponent (target);

                    if (menuIndex >= 0)
                    {
                        menuBar->showMenu (menuIndex);
                        return snapshotAfterAction();
                    }
                }
            }

            if (canUseSemanticClick)
            {
                if (invokeAccessibleClick (*target))
                {
                    return snapshotAfterAction();
                }

            }

            synthesizeComponentClick (*target, buttonModifiers, clickCount, localPoint);
            return snapshotAfterAction();
        }

        juce::var doubleClick (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            juce::ModifierKeys keyboardModifiers;
            if (!parsePointerModifiers(params, keyboardModifiers)) {
                return error("invalid_modifiers", "modifiers must be a comma-separated string of shift, ctrl, alt, cmd.");
            }

            auto resolution = resolveTarget (params, true, true);

            if (!resolution.error.isVoid())
                return resolution.error;

            auto* target = resolution.component;

            if (auto validationError = validateInputTarget (*target, params); !validationError.isVoid())
                return validationError;

            if (isTrial (params))
                return actionabilityResult (*target);

            auto* button = dynamic_cast<juce::Button*>(target);
            if (button != nullptr && keyboardModifiers.getRawFlags() == 0) {
                button->triggerClick();
                button->triggerClick();
            } else {
                synthesizeComponentClick (*target, keyboardModifiers.withFlags(juce::ModifierKeys::leftButtonModifier), 2, targetCentreLocal (*target));
            }

            return snapshotAfterAction();
        }

        juce::var rightClick (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            juce::ModifierKeys keyboardModifiers;
            if (!parsePointerModifiers(params, keyboardModifiers)) {
                return error("invalid_modifiers", "modifiers must be a comma-separated string of shift, ctrl, alt, cmd.");
            }

            auto resolution = resolveTarget (params, true, true);

            if (!resolution.error.isVoid())
                return resolution.error;

            auto* target = resolution.component;

            if (auto validationError = validateInputTarget (*target, params); !validationError.isVoid())
                return validationError;

            if (isTrial (params))
                return actionabilityResult (*target);

            synthesizeComponentClick (*target, keyboardModifiers.withFlags(juce::ModifierKeys::rightButtonModifier), 1, targetCentreLocal (*target));

            const auto menuItem = getString (params, "menuItem", {});
            if (menuItem.isNotEmpty())
            {
                auto* menuLocator = new juce::DynamicObject();
                menuLocator->setProperty ("role", "menuItem");
                menuLocator->setProperty ("name", menuItem);
                menuLocator->setProperty ("exact", true);

                juce::DynamicObject menuParams;
                menuParams.setProperty ("locator", juce::var (menuLocator));
                menuParams.setProperty ("force", true);

                auto item = resolveTarget (menuParams, true, true);

                if (!item.error.isVoid())
                    return item.error;

                synthesizeComponentClick (*item.component, juce::ModifierKeys(), 1, targetCentreLocal (*item.component));
            }

            return snapshotAfterAction();
        }

        juce::var clickXY (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto* coordinateRoot = pointerCoordinateRoot (params);

            if (coordinateRoot == nullptr)
                return error ("window_not_found", "No automation window matched target: " + getString (params, "target", "root"));

            const auto rootPoint = juce::Point<int> { getInt (params, "x", 0), getInt (params, "y", 0) };

            // Keyboard modifiers (Cmd-click, Shift-click) and the right button
            // go through the real mouse path, as a user's click would.
            juce::ModifierKeys keys;
            if (!parsePointerModifiers (params, keys))
                return error ("invalid_modifiers", "Modifiers must be a comma-separated list of shift, ctrl, alt and cmd.");

            auto button = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto buttonName = getString (params, "button", {});
            if (buttonName.isNotEmpty() && !parseMouseButton (buttonName, button))
                return error ("invalid_button", "Unknown mouse button: " + buttonName);

            const bool plain = keys.getRawFlags() == 0 && button.isLeftButtonDown();

            if (coordinateRoot != nullptr)
            {
                if (auto* target = findComponentAt (*coordinateRoot, rootPoint))
                {
                    if (target->isEnabled())
                    {
                        if (auto* toggle = dynamic_cast<juce::Button*> (target); toggle != nullptr && plain)
                            toggle->triggerClick();
                        else
                            synthesizeClickAt (*coordinateRoot, rootPoint, keys, button);
                    }
                }
                else
                {
                    synthesizeClickAt (*coordinateRoot, rootPoint, keys, button);
                }
            }

            return snapshotAfterAction();
        }

        juce::var mouseMove (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto* coordinateRoot = pointerCoordinateRoot (params);

            if (coordinateRoot == nullptr)
                return error ("window_not_found", "No automation window matched target: " + getString (params, "target", "root"));

            const bool held = pointerIsHeld();
            const auto point = pointFromParams (params, "x", "y");
            if (held) {
                heldPointerRoot = coordinateRoot;
                heldPointerPosition = point;
            }
            sendPeerMouseEvent (*coordinateRoot, point,
                                held ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(),
                                held ? 1.0f : 0.0f);
            return snapshotAfterAction();
        }

        juce::var mouseButton (juce::DynamicObject& params, bool isDown)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto* coordinateRoot = pointerCoordinateRoot (params);

            if (coordinateRoot == nullptr)
                return error ("window_not_found", "No automation window matched target: " + getString (params, "target", "root"));

            if (coordinateRoot->getPeer() == nullptr) {
                return error ("window_not_found", "The automation window has no native peer.");
            }
            heldPointerRoot = isDown ? coordinateRoot : nullptr;
            heldPointerPosition = pointFromParams (params, "x", "y");
            sendPeerMouseEvent (*coordinateRoot,
                                heldPointerPosition,
                                isDown ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(),
                                isDown ? 1.0f : 0.0f);
            return snapshotAfterAction();
        }

        juce::var wheel (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto* coordinateRoot = pointerCoordinateRoot (params);

            if (coordinateRoot == nullptr)
                return error ("window_not_found", "No automation window matched target: " + getString (params, "target", "root"));

            if (auto* peer = coordinateRoot->getPeer())
            {
                juce::MouseWheelDetails details;
                details.deltaX = (float) params.getProperty ("deltaX");
                details.deltaY = (float) params.getProperty ("deltaY");
                details.isReversed = (bool) params.getProperty ("isReversed");
                details.isSmooth = true;
                details.isInertial = false;

                const auto peerPoint = peerPointFor (*peer, *coordinateRoot, pointFromParams (params, "x", "y"));
               #if JUCE_MAC || JUCE_LINUX || JUCE_BSD
                setVirtualPointer (peer->localToGlobal (peerPoint));
               #endif
                peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, peerPoint, juce::Time::currentTimeMillis(), details);
            }

            return snapshotAfterAction();
        }

        juce::var dragXY (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto* coordinateRoot = pointerCoordinateRoot (params);

            if (coordinateRoot == nullptr)
                return error ("window_not_found", "No automation window matched target: " + getString (params, "target", "root"));

            auto start = pointFromParams (params, "x", "y");
            auto end = pointFromParams (params, "toX", "toY");

            auto button = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto buttonName = getString (params, "button", {});
            if (buttonName.isNotEmpty() && !parseMouseButton (buttonName, button))
                return error ("invalid_button", "Unknown mouse button: " + buttonName);

            if (auto* target = findComponentAt (*coordinateRoot, start))
            {
                synthesizeDragOn (*target, start, end, getDragSteps (params), button);
                return snapshotAfterAction();
            }

            return error ("locator_not_found", "No component was found at the drag start point.");
        }

        juce::var typeText (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto resolution = resolveTarget (params, true, true);

            if (!resolution.error.isVoid())
                return resolution.error;

            auto* target = resolution.component;

            if (auto validationError = validateInputTarget (*target, params); !validationError.isVoid())
                return validationError;

            if (isTrial (params))
                return actionabilityResult (*target);

            target->grabKeyboardFocus();
            const auto text = getString (params, "text", {});

            if (auto* editor = dynamic_cast<juce::TextEditor*> (target))
            {
                editor->insertTextAtCaret (text);
            }
            else if (auto* codeEditor = dynamic_cast<juce::CodeEditorComponent*> (target))
            {
                codeEditor->insertTextAtCaret (text);
            }
            else if (auto* label = dynamic_cast<juce::Label*> (target))
            {
                label->setText (label->getText() + text, juce::sendNotification);
            }
            else if (auto* peer = getRootPeer())
            {
                for (int i = 0; i < text.length(); ++i)
                    peer->handleKeyPress (0, text[i]);
            }

            return snapshotAfterAction();
        }

        juce::var fill (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto resolution = resolveTarget (params, true, true);

            if (!resolution.error.isVoid())
                return resolution.error;

            auto* target = resolution.component;

            if (auto validationError = validateInputTarget (*target, params, false); !validationError.isVoid())
                return validationError;

            if (isTrial (params))
                return actionabilityResult (*target);

            const auto text = getString (params, "text", {});

            if (auto* editor = dynamic_cast<juce::TextEditor*> (target))
            {
                editor->setText (text, juce::sendNotification);
                return snapshotAfterAction();
            }

            if (auto* codeEditor = dynamic_cast<juce::CodeEditorComponent*> (target))
            {
                codeEditor->loadContent (text);
                return snapshotAfterAction();
            }

            if (auto* label = dynamic_cast<juce::Label*> (target))
            {
                label->setText (text, juce::sendNotification);
                return snapshotAfterAction();
            }

            return error ("target_not_editable", "Target component does not support semantic fill.");
        }

        juce::var clear (juce::DynamicObject& params)
        {
            if (!options.allowInput)
                return error ("input_disabled", "Automation input is disabled for this session.");

            auto resolution = resolveTarget (params, true, true);

            if (!resolution.error.isVoid())
                return resolution.error;

            auto* target = resolution.component;

            if (auto validationError = validateInputTarget (*target, params, false); !validationError.isVoid())
                return validationError;

            if (isTrial (params))
                return actionabilityResult (*target);

            if (auto* editor = dynamic_cast<juce::TextEditor*> (target))
            {
                editor->clear();
                return snapshotAfterAction();
            }

            if (auto* codeEditor = dynamic_cast<juce::CodeEditorComponent*> (target))
            {
                codeEditor->loadContent ({});
                return snapshotAfterAction();
            }

            if (auto* label = dynamic_cast<juce::Label*> (target))
            {
                label->setText ({}, juce::sendNotification);
                return snapshotAfterAction();
            }

            return error ("target_not_editable", "Target component does not support semantic clear.");
        }
