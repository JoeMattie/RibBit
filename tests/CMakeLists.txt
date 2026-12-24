# Checks written by people who did not write the code. Each folder keeps its own file list, like the
# libraries do. Copy the endtoend folder to start another one, and add it here.
iconsequence_test_folder(endtoend
    DEPENDS_ON iconsequence::songfile iconsequence::export)
