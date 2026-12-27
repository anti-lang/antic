# A call on a handle of anti.graphics that names nothing open. [LIB-2] [LIB-35]
# tests/std/graphics_stale.anti runs the case its argument names, and the
# program ends at the call with the name of the function. Run with cmake -P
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

program_expect("open at the end" COMMAND "${WORK}/stale" none STATUS 0
               OUT "none\n")
