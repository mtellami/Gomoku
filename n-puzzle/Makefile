PYTHON ?= python3
NAME := npuzzle

.PHONY: all clean fclean re test

all: $(NAME)

$(NAME): npuzzle.py
	cp $< $@.tmp
	chmod +x $@.tmp
	mv $@.tmp $@

clean:
	$(RM) $(NAME).tmp

fclean: clean
	$(RM) $(NAME)

re:
	$(MAKE) fclean
	$(MAKE) all

test: all
	PYTHONDONTWRITEBYTECODE=1 $(PYTHON) -m unittest discover -s tests -v
