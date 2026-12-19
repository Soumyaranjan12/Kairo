idf_component_register(
    SRCS "main.c" "board/cheeko_board.c"
    INCLUDE_DIRS "." "board"
    REQUIRES driver
)
