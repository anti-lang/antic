# A call on a handle of anti.graphics that names nothing open. [LIB-2] [LIB-35] [LIB-36]
# tests/std/graphics_stale.anti runs the case its argument names, and the
# program ends at the call with the name of the function. A paint that does not
# fit ends it with a message of its own. Run with cmake -P
# and these values:
#   ANTIC     the antic executable
#   RUNTIME   the runtime archive
#   SOURCE    tests/std/graphics_stale.anti
#   WORK      a directory this run writes into

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/../program_output.cmake")

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
antic_program("${WORK}/stale" "${SOURCE}")

function(stale case operation)
    program_expect("${case}" COMMAND "${WORK}/stale" ${case} ABORTS
                   OUT "${case}\n"
                   ERR "FAIL graphics\nanti: stale handle in `${operation}`\n")
endfunction()

stale(never_opened "Window.time")
stale(canvas "Canvas.circle")
stale(closed_inside_a_text "Canvas.text")
stale(unloaded_texture "Canvas.texture")
stale(sprite_of_an_unloaded_texture "Canvas.sprite")
stale(size_of_an_unloaded_texture "Texture.sprite")
stale(cell_of_an_unloaded_texture "Texture.frame")
stale(sprite_after_the_window "Canvas.sprite")
stale(empty_font "Canvas.text_ex")
stale(width_in_an_empty_font "Canvas.text_width_ex")
stale(width_after_the_window "Canvas.text_width")
stale(closed_by_the_loop "Window.close")
stale(size_after_the_loop "Window.screen_width")
stale(monitor_after_the_loop "Window.monitor_width")
stale(frames_after_the_loop "Window.frames")
stale(unloaded_twice "Font.unload")
stale(texture_of_a_closed_window "Canvas.texture")
stale(sprite_of_a_closed_window "Canvas.sprite")
stale(font_of_a_closed_window "Canvas.text_ex")
stale(canvas_after_paint "Canvas.circle")
stale(canvas_in_the_next_paint "Canvas.square")
stale(clear_after_paint "Canvas.clear")
stale(line_after_paint "Canvas.line")
stale(text_after_paint "Canvas.text")
stale(width_after_paint "Canvas.text_width")
stale(paint_of_an_unloaded_image "Texture.paint")
stale(canvas_after_paint_closed_the_window "Canvas.square")
stale(image_of_a_closed_window "Canvas.texture")
stale(paint_of_a_closed_window "Texture.paint")
program_expect(window_closed_by_paint
               COMMAND "${WORK}/stale" window_closed_by_paint ABORTS
               OUT "window_closed_by_paint\nclosed\n"
               ERR "FAIL graphics\nanti: stale handle in `Texture.paint`\n")

function(stopped case message)
    program_expect("${case}" COMMAND "${WORK}/stale" ${case} STATUS 1
                   OUT "${case}\n" ERR "${message}\n")
endfunction()

stopped(paint_of_a_loaded_image
    "`Texture.paint` takes an image of `Texture.make`, and this one was loaded")
set(painting "of an image that is being painted")
stopped(paint_into_itself "`Texture.paint` ${painting}")
stopped(paint_into_itself_by_another "`Texture.paint` ${painting}")
stopped(texture_into_itself "`Canvas.texture` ${painting}")
stopped(sprite_into_itself "`Canvas.sprite` ${painting}")
stopped(unload_in_paint "`Texture.unload` ${painting}")
stopped(frame_in_paint "`Window.frames` starts a frame inside a `Texture.paint`")
set(waits "on a canvas that waits for the end of a `Texture.paint`")
stopped(canvas_of_the_frame_in_paint "`Canvas.square` ${waits}")
stopped(canvas_of_the_outer_paint "`Canvas.square` ${waits}")
stopped(paint_on_a_worker "`Texture.paint` runs on the main thread alone")

program_expect("open at the end" COMMAND "${WORK}/stale" none STATUS 0
               OUT "none\n")
